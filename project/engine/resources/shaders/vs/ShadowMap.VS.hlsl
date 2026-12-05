#include "../shaderStructs/MeshInstances.hlsli"

cbuffer LightView : register(b1) {
    float4x4 lightViewProjection;
};

struct ShadowVertex {
    float4 position : SV_POSITION;
    float2 texcoord : TEXCOORD0;
    nointerpolation float alpha : TEXCOORD1;
};

ShadowVertex main(uint vertexId : SV_VertexID, uint instanceId : SV_InstanceID) {
    // 通常描画と同じワールド行列と頂点バッファで、アニメーション中の形も影に反映する。
    ShadowVertex output;
    const MeshVertexSrvData vertex = meshVertices[meshIndex][vertexId];
    const MeshInstanceGpuData instance = meshInstances[firstInstance + instanceId];
    output.position = mul(mul(vertex.position, instance.transform.World), lightViewProjection);
    output.texcoord = mul(float4(vertex.texcoord, 0.0f, 1.0f), instance.material.uvTransform).xy;
    output.alpha = instance.material.color.a;
    return output;
}
