#include "../shaderStructs/hlslTypeToCpp.h"

ConstantBuffer<ObjectTransformGpuData> objectTransform : register(b0);
ConstantBuffer<LightViewProjectionMatrices> lightViewProjection : register(b1);

struct ShadowVertex {
    float4 position : SV_POSITION;
    float2 texcoord : TEXCOORD0;
};

ShadowVertex main(float4 position : POSITION0, float2 texcoord : TEXCOORD0) {
    ShadowVertex output;
    output.position = mul(mul(position, objectTransform.World), lightViewProjection.lightViewProjection);
    output.texcoord = texcoord;
    return output;
}
