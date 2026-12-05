#include "../shaderStructs/hlslTypeToCpp.h"

Texture2D<float4> albedoTexture : register(t0);
SamplerState materialSampler : register(s0);

// 頂点シェーダーとセマンティクスの順序を揃え、UVを同じレジスタから受け取る。
void main(float4 position : SV_POSITION, float2 texcoord : TEXCOORD0, nointerpolation float alpha : TEXCOORD1) {
    // G-bufferと同じ基準で透明なテクセルを除き、残りはハードウェアに深度だけ書かせる。
    if (albedoTexture.Sample(materialSampler, texcoord).a * alpha == 0.0f) {
        discard;
    }
}
