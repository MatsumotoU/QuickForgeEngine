#include "../ShaderStructs/Font.hlsli"
#include "../ShaderStructs/hlslTypeToCpp.h"

StructuredBuffer<GlyphForGPU> gGlyph : register(t0);

VertexShaderOutput main(MeshVertexData input, uint32_t instanceId : SV_InstanceID)
{
    VertexShaderOutput output;
    output.position = mul(input.position, gGlyph[instanceId].WVP);
    
    // 既存のスプライトと同じ四角形から、アトラス内の文字の領域を参照する。
    float2 uv;
    uv.x = lerp(gGlyph[instanceId].texCoords.x, gGlyph[instanceId].texCoords.z, input.texcoord.x);
    uv.y = lerp(gGlyph[instanceId].texCoords.y, gGlyph[instanceId].texCoords.w, input.texcoord.y);
    output.texcoord = uv;
    
    return output;
}
