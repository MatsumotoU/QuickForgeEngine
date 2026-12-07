#include "../ShaderStructs/Object3d.GBuffer.hlsli"
#include "../ShaderStructs/hlslTypeToCpp.h"

// PS では描画中のモデルの材質を直接参照する。
ConstantBuffer<MaterialGpuData> gMaterial : register(b0);
Texture2D<float32_t4> albedoTexture : register(t0);
SamplerState gSampler : register(s0);

struct PixelShaderOutput
{
    float32_t4 position : SV_Target0;
    float32_t4 normal : SV_Target1;
    float32_t4 color : SV_Target2;
    float32_t4 packedTexture : SV_Target3;
};
PixelShaderOutput main(VertexShaderOutput input)
{
    PixelShaderOutput output;
    const float2 uv = mul(float4(input.texcoord, 0.0f, 1.0f), gMaterial.uvTransform).xy;
    float32_t4 textureColor = albedoTexture.Sample(gSampler, uv);
    
    float alpha = gMaterial.color.a * textureColor.a;

    if (alpha == 0.0f)
    {
        discard;
    }
    
    // 半精度でビットを失わないよう、マスクを8ビットずつ位置と法線に分ける。
    // 位置の w == 0 は背景なので、形状を描いた画素では上位8ビットに1を足す。
    output.position = float32_t4(input.worldPosition, float32_t((gMaterial.outlineMask >> 8u) + 1u));
    output.normal = float32_t4(normalize(input.normal), float32_t(gMaterial.outlineMask & 0xffu));
    output.color = float32_t4(gMaterial.color.rgb * textureColor.rgb, alpha);
    output.packedTexture = float32_t4(gMaterial.metallic, gMaterial.smoothness, gMaterial.receiveShadow, alpha);
    return output;
}
