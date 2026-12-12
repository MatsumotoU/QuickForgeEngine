#include "../ShaderStructs/Object3d.hlsli"
#include "../ShaderStructs/hlslTypeToCpp.h"

static const float ditherMatrix[4][4] =
{
    { 0.0 / 16.0, 8.0 / 16.0, 2.0 / 16.0, 10.0 / 16.0 },
    { 12.0 / 16.0, 4.0 / 16.0, 14.0 / 16.0, 6.0 / 16.0 },
    { 3.0 / 16.0, 11.0 / 16.0, 1.0 / 16.0, 9.0 / 16.0 },
    { 15.0 / 16.0, 7.0 / 16.0, 13.0 / 16.0, 5.0 / 16.0 }
};

ConstantBuffer<MaterialGpuData> gMaterial : register(b0);
ConstantBuffer<DirectionalLight> gDirectionalLight : register(b1);
ConstantBuffer<CameraForGPU> gCamera : register(b2);
Texture2D<float32_t4> gTexture : register(t0);
TextureCube<float32_t4> gCubeTexture : register(t1);
SamplerState gSampler : register(s0);

struct PixelShaderOutput{
    float32_t4 color : SV_TARGET0;
};
PixelShaderOutput main(VertexShaderOutput input)
{
    PixelShaderOutput output;
    float4 transformedUV = mul(float32_t4(input.texcoord, 0.0f, 1.0f), gMaterial.uvTransform);
    float32_t4 textureColor = gTexture.Sample(gSampler, transformedUV.xy);
    
    float alpha = gMaterial.color.a * textureColor.a;

    if (alpha == 0.0f)
    {
        discard;
    }

    float metallic = saturate(gMaterial.metallic);
    float smoothness = saturate(gMaterial.smoothness);
    float3 baseColor = gMaterial.color.rgb * textureColor.rgb;
    float3 lightColor = gDirectionalLight.color.rgb * gDirectionalLight.intensity;
    float3 normal = normalize(input.normal);
    float3 toLight = -normalize(gDirectionalLight.direction);
    float3 toEye = normalize(gCamera.cameraPosition - input.worldPosition);

    // 金属に近づくほど拡散反射を減らし、素材の色を鏡面反射に移す。
    float halfLambert = pow(saturate(dot(normal, toLight)) * 0.5f + 0.5f, 2.0f);
    float3 diffuse = baseColor * (1.0f - metallic) * halfLambert;

    // 非金属は滑らかさがゼロなら白い反射を加えず、滑らかなほど光沢を狭くする。
    float3 specularColor = lerp(float3(0.04f, 0.04f, 0.04f) * smoothness, baseColor, metallic);
    float3 halfVector = normalize(toLight + toEye);
    float exponent = lerp(8.0f, 128.0f, smoothness);
    float3 specular = specularColor * pow(saturate(dot(normal, halfVector)), exponent);

    // 環境マップにも同じ反射色を適用し、粗い面では映り込みを弱める。
    float3 reflection = reflect(-toEye, normal);
    float3 environment = gCubeTexture.Sample(gSampler, reflection).rgb * specularColor * smoothness;
    output.color.rgb = (diffuse + specular) * lightColor + environment;
    output.color.a = alpha;

    return output;
}
