#include "../shaderStructs/hlslTypeToCpp.h"

ConstantBuffer<MaterialGpuData> material : register(b0);
Texture2D<float4> albedoTexture : register(t0);
SamplerState materialSampler : register(s0);

// 頂点シェーダーとセマンティクスの順序を揃え、UVを同じレジスタから受け取る。
void main(float4 position : SV_POSITION, float2 texcoord : TEXCOORD0) {
    // G-bufferと同じ基準で透明なテクセルを除き、残りはハードウェアに深度だけ書かせる。
    const float2 uv = mul(float4(texcoord, 0.0f, 1.0f), material.uvTransform).xy;
    if (albedoTexture.Sample(materialSampler, uv).a * material.color.a == 0.0f) {
        discard;
    }
}
