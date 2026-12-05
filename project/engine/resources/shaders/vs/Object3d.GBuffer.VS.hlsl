#include "../ShaderStructs/Object3d.GBuffer.hlsli"
#include "../ShaderStructs/MeshInstances.hlsli"

VertexShaderOutput main(uint vertexId : SV_VertexID, uint instanceId : SV_InstanceID)
{
    const MeshVertexSrvData input = meshVertices[meshIndex][vertexId];
    const MeshInstanceGpuData instance = meshInstances[firstInstance + instanceId];
    VertexShaderOutput output;
    output.position = mul(input.position, instance.transform.WVP);
    output.texcoord = mul(float4(input.texcoord, 0.0f, 1.0f), instance.material.uvTransform).xy;
    output.normal = normalize(mul(input.normal, (float3x3) instance.transform.World));
    output.worldPosition = mul(input.position, instance.transform.World).xyz;
    output.color = instance.material.color;
    output.surface = float3(instance.material.metallic, instance.material.smoothness, instance.material.receiveShadow);
    output.outlineMask = instance.material.outlineMask;
    return output;
}
