Texture2D<float4> inputTexture : register(t0);
RWTexture2D<float4> outputTexture : register(u0);

[numthreads(8, 8, 1)]
void main(uint3 dispatchThreadId : SV_DispatchThreadID) {
    uint width, height;
    outputTexture.GetDimensions(width, height);
    // 画面サイズがスレッドグループの倍数でなくても、右端と下端を範囲内だけ処理する。
    if (dispatchThreadId.x >= width || dispatchThreadId.y >= height) {
        return;
    }

    const float4 color = inputTexture.Load(int3(dispatchThreadId.xy, 0));
    // RGBに輝度の重みを掛け、元の透明度を出力へ引き継ぐ。
    const float luminance = dot(color.rgb, float3(0.2126f, 0.7152f, 0.0722f));
    outputTexture[dispatchThreadId.xy] = float4(luminance, luminance, luminance, color.a);
}
