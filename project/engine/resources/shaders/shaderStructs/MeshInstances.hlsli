#ifndef QFE_MESH_INSTANCES_HLSLI
#define QFE_MESH_INSTANCES_HLSLI

#include "hlslTypeToCpp.h"

// CPU の MeshVertexData と同じ48バイトで SRV から読む。
struct MeshVertexSrvData {
    float4 position;
    float2 texcoord;
    float3 normal;
    float3 padding;
};

StructuredBuffer<MeshInstanceGpuData> meshInstances : register(t0);
StructuredBuffer<MeshVertexSrvData> meshVertices[] : register(t1);
cbuffer MeshDraw : register(b0) {
    uint meshIndex;
    uint firstInstance;
};

#endif
