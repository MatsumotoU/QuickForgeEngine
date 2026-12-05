#include "../ShaderStructs/Font.hlsli"
#include "../ShaderStructs/hlslTypeToCpp.h"

ConstantBuffer<MsdfFontParameters> g_Constants : register(b0);
Texture2D<float4> g_MsdfAtlas : register(t0);
// 距離値は補間してから輪郭を復元するため、既存の LinearClamp を使う。
SamplerState g_Sampler : register(s3);

float median(float r, float g, float b)
{
    return max(min(r, g), min(max(r, g), b));
}

struct PixelShaderOutput
{
    float4 color : SV_TARGET0;
};

PixelShaderOutput main(VertexShaderOutput input)
{
    PixelShaderOutput output;

    float3 sampleColor = g_MsdfAtlas.Sample(g_Sampler, input.texcoord).rgb;
    float sd = median(sampleColor.r, sampleColor.g, sampleColor.b);

    // 文字の距離を画面上のピクセル幅に換算して、拡縮や遠近で輪郭を滑らかに保つ。
    float2 unitRange = g_Constants.DistanceRange / g_Constants.AtlasSize;
    float2 screenTexSize = 1.0 / max(fwidth(input.texcoord), 1e-6);
    float screenPxRange = max(0.5 * dot(unitRange, screenTexSize), 1.0);
    float alpha = saturate((sd - g_Constants.DistanceCenter) * screenPxRange + 0.5);
    clip(alpha - 1e-6);
    output.color = float4(g_Constants.Color.rgb, g_Constants.Color.a * alpha);
    return output;
}
