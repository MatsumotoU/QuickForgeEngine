#include "../shaderStructs/hlslTypeToCpp.h"

cbuffer SceneLightingConstants : register(b0) {
    float4x4 inverseViewProjection;
    float4x4 lightViewProjection;
    float3 cameraPosition;
    uint lightCount;
    uint shadowLightIndex;
    uint skyVisible;
    uint deathScreenActive;
    float inverseShadowDepthRange;
    uint transparentBackground;
};

Texture2D<float4> positions : register(t0);
Texture2D<float4> normals : register(t1);
Texture2D<float4> albedo : register(t2);
Texture2D<float4> materials : register(t3);
TextureCube<float4> sky : register(t4);
StructuredBuffer<DirectionalLightGpu> lights : register(t5);
Texture2D<float> shadowMap : register(t6);
SamplerState skySampler : register(s3);
RWTexture2D<unorm float4> sceneColor : register(u0);

float ShadowVisibility(float3 position, float nDotL) {
    const float3 lightClip = mul(float4(position, 1.0f), lightViewProjection).xyz;
    const float2 uv = lightClip.xy * float2(0.5f, -0.5f) + 0.5f;
    if (any(uv <= 0.0f) || any(uv >= 1.0f) || lightClip.z <= 0.0f || lightClip.z >= 1.0f) {
        return 1.0f;
    }

    uint width, height;
    shadowMap.GetDimensions(width, height);
    const int2 lastPixel = int2(width, height) - 1;
    const int2 pixel = int2(uv * float2(width, height));
    // 斜めの面と半精度のワールド座標では誤差が大きくなるため、深度比較に余裕を持たせる。
    const float positionError = max(abs(position.x), max(abs(position.y), abs(position.z))) * 0.0005f;
    const float receiverDepth = lightClip.z - (0.04f + 0.16f * (1.0f - nDotL) + positionError) * inverseShadowDepthRange;
    float visibility = 0.0f;
    [unroll] for (int y = -1; y <= 1; ++y) {
        [unroll] for (int x = -1; x <= 1; ++x) {
            const int2 tap = clamp(pixel + int2(x, y), int2(0, 0), lastPixel);
            visibility += receiverDepth <= shadowMap.Load(int3(tap, 0)) ? 1.0f : 0.0f;
        }
    }
    // 影の描画範囲がカメラと一緒に動いても、範囲の端を急に切り替えない。
    const float2 edge = min(uv, 1.0f - uv);
    const float fade = saturate(min(min(edge.x, edge.y), 1.0f - lightClip.z) * 20.0f);
    return lerp(1.0f, visibility / 9.0f, fade);
}

float3 SampleSky(float3 direction, float mip) {
    return skyVisible != 0 ? sky.SampleLevel(skySampler, direction, mip).rgb : float3(0.1f, 0.1f, 0.15f);
}

float3 CompressHighlights(float3 color) {
    // 既存の8-bitのシーン出力に合わせ、高輝度だけを色相を保ちながら圧縮する。
    const float peak = max(color.r, max(color.g, color.b));
    const float shoulder = 0.8f;
    if (peak <= shoulder) return color;
    const float mapped = shoulder + (1.0f - shoulder) * (1.0f - exp(-(peak - shoulder) / (1.0f - shoulder)));
    return color * (mapped / peak);
}

[numthreads(8, 8, 1)]
void main(uint3 threadId : SV_DispatchThreadID) {
    uint width, height;
    sceneColor.GetDimensions(width, height);
    if (threadId.x >= width || threadId.y >= height) return;

    const int3 pixel = int3(threadId.xy, 0);
    const float4 position = positions.Load(pixel);
    // 他のカメラの描画を残すため、モデルがなかった画素は透明にする。
    if (transparentBackground != 0 && position.w == 0.0f) {
        sceneColor[threadId.xy] = 0.0f;
        return;
    }
    if (deathScreenActive != 0) {
        const bool selected = position.w != 0.0f && materials.Load(pixel).b > 2.5f;
        sceneColor[threadId.xy] = float4(selected ? 1.0f : 0.0f, 0.0f, 0.0f, 1.0f);
        return;
    }
    if (position.w == 0.0f) {
        // 背景の方向は既存のカメラと逆ビュー射影行列から求める。
        const float2 ndc = (float2(threadId.xy) + 0.5f) / float2(width, height) * float2(2, -2) + float2(-1, 1);
        const float4 worldFar = mul(float4(ndc, 1.0f, 1.0f), inverseViewProjection);
        sceneColor[threadId.xy] = float4(SampleSky(normalize(worldFar.xyz / worldFar.w - cameraPosition), 0.0f), 1.0f);
        return;
    }

    const float3 normal = normalize(normals.Load(pixel).xyz);
    float4 surface = albedo.Load(pixel);
    if (transparentBackground != 0) {
        // G-buffer の色にはすでにアルファが掛かっている。画面合成で再び掛ける前に戻す。
        surface.rgb /= max(surface.a, 0.0001f);
    }
    const float4 material = materials.Load(pixel);
    float lightAmount = 0.12f;
    if (lightCount == 0) {
        lightAmount += saturate(normal.y);
    }
    for (uint i = 0; i < lightCount; ++i) {
        const float4 light = lights[i].directionAndIntensity;
        const float nDotL = saturate(dot(normal, -light.xyz));
        float visibility = 1.0f;
        if (i == shadowLightIndex && material.b > 0.5f && nDotL > 0.0f) {
            visibility = ShadowVisibility(position.xyz, nDotL);
        }
        lightAmount += nDotL * light.w * visibility;
    }

    float3 color = surface.rgb * lightAmount;
    if (material.g > 0.1f) {
        // 鏡面反射はキューブマップで近似し、粗い面ほど低い解像度のミップを使う。
        const float3 viewDir = normalize(cameraPosition - position.xyz);
        const float3 f0 = lerp(0.04f, surface.rgb, saturate(material.r));
        const float3 fresnel = f0 + (1.0f - f0) * pow(1.0f - saturate(dot(normal, viewDir)), 5.0f);
        const float3 weight = saturate(fresnel * lerp(0.25f, 1.0f, saturate(material.g)));
        const float3 reflected = SampleSky(reflect(-viewDir, normal), (1.0f - saturate(material.g)) * 4.0f);
        color = color * (1.0f - saturate(material.r)) * (1.0f - weight) + reflected * weight;
    }
    sceneColor[threadId.xy] = float4(CompressHighlights(color), surface.a);
}
