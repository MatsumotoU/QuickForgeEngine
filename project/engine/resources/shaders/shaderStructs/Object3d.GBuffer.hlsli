struct VertexShaderOutput
{
    float32_t4 position : SV_Position;
    float32_t2 texcoord : TEXCOORD0;
    float32_t3 normal : NORMAL0;
    float32_t3 worldPosition : POSITION0;
    nointerpolation float4 color : COLOR0;
    nointerpolation float3 surface : TEXCOORD1;
    nointerpolation uint outlineMask : TEXCOORD2;
};
