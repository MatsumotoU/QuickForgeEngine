#ifndef QFE_MESH_INSTANCES_HLSLI
#define QFE_MESH_INSTANCES_HLSLI

#include "hlslTypeToCpp.h"

// 個体ごとの変換行列とマテリアルは、描画バッチ間で同じバッファを共有する。
StructuredBuffer<MeshInstanceGpuData> meshInstances : register(t0);
cbuffer MeshDraw : register(b0) {
    uint firstInstance;
};

#endif
