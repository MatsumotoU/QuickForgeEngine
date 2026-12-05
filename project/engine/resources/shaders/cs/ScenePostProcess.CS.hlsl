Texture2D<float4> sceneColor : register(t0);
Texture2D<float4> worldPosition : register(t1);
Texture2D<float4> normalAndOutline : register(t2);
Texture2D<float> sceneDepth : register(t3);
RWTexture2D<unorm float4> outputTexture : register(u0);

cbuffer PostProcessConstants : register(b0) {
    float vignetteIntensity;
    float vignetteStart;
    float bloomThreshold;
    float bloomIntensity;
    float bloomRadius;
    float fogStart;
    float fogRange;
    float fogEnabled;
    float3 cameraPosition;
    uint pixelBlockSize;
    float3 fogColor;
    float padding1;
    float depthScale;
    float depthBias;
    uint perspectiveDepth;
    uint maxOutlineWidth;
    float4 outlineStyles[16];
};

float ViewDepth(float ndcDepth) {
    return perspectiveDepth != 0u ? rcp(max(mad(depthScale, ndcDepth, depthBias), 1e-7f)) : ndcDepth * depthScale;
}

uint LoadOutlineMask(int2 pixel) {
    const uint positionBits = uint(worldPosition.Load(int3(pixel, 0)).w);
    if (positionBits == 0u) return 0u;
    const uint normalBits = uint(normalAndOutline.Load(int3(pixel, 0)).w);
    return ((positionBits - 1u) << 8u) | normalBits;
}

bool ResolveOutlineColor(uint mask, int distanceSquared, out float3 color) {
    float3 sum = 0.0f;
    uint count = 0u;
    float smallestWidth = float(maxOutlineWidth) + 1.0f;
    // 外側に太い色を残し、同じ画素を覆う細い色を手前に重ねる。同じ幅は線形色で混ぜる。
    [loop] while (mask != 0u) {
        const uint styleIndex = firstbitlow(mask);
        mask &= mask - 1u;
        const float4 style = outlineStyles[styleIndex];
        if (float(distanceSquared) > style.w * style.w || style.w > smallestWidth) continue;
        if (style.w < smallestWidth) {
            smallestWidth = style.w;
            sum = 0.0f;
            count = 0u;
        }
        sum += style.rgb;
        ++count;
    }
    color = sum / float(max(count, 1u));
    return count != 0u;
}

float3 ApplyDepthOutline(int2 pixel, int2 lastPixel, float3 color) {
    const float centerDepth = sceneDepth.Load(int3(pixel, 0));
    const bool background = worldPosition.Load(int3(pixel, 0)).w == 0.0f;
    const float centerViewDepth = ViewDepth(centerDepth);
    const int radius = int(maxOutlineWidth);
    int bestDistance = radius * radius + 1;
    float bestDepth = 1.0f;
    float3 result = color;
    [loop] for (int y = -radius; y <= radius; ++y) {
        [loop] for (int x = -radius; x <= radius; ++x) {
            const int distanceSquared = x * x + y * y;
            const int2 neighbor = pixel + int2(x, y);
            if (distanceSquared == 0 || distanceSquared > radius * radius || distanceSquared > bestDistance ||
                any(neighbor < 0) || any(neighbor > lastPixel)) continue;

            // 手前にある対象の輪郭だけを合成し、遮蔽物の上には描かない。
            const float neighborDepth = sceneDepth.Load(int3(neighbor, 0));
            if (neighborDepth >= centerDepth || (distanceSquared == bestDistance && neighborDepth >= bestDepth)) continue;
            const uint mask = LoadOutlineMask(neighbor);
            if (mask == 0u) continue;

            // 距離とサンプル間隔に応じて閾値を広げ、同じ面の緩やかな傾斜を輪郭にしない。
            const float neighborViewDepth = ViewDepth(neighborDepth);
            const float threshold = max(0.04f, perspectiveDepth != 0u ? neighborViewDepth * 0.006f : 0.0f);
            if (!background && centerViewDepth - neighborViewDepth <= threshold * sqrt(float(distanceSquared))) continue;
            float3 outlineColor;
            if (!ResolveOutlineColor(mask, distanceSquared, outlineColor)) continue;
            bestDistance = distanceSquared;
            bestDepth = neighborDepth;
            result = outlineColor;
        }
    }
    return result;
}

float3 ExtractHighlight(float3 color) {
    // 最大成分で輝点を抽出し、彩度の高い発光色も元の色相でにじませる。
    const float peak = max(color.r, max(color.g, color.b));
    return color * (max(peak - bloomThreshold, 0.0f) / max(peak, 1e-5f));
}

float3 SampleHighlight(int2 pixel, int2 lastPixel) {
    // 画面外を黒として読むと端だけブルームが弱まるため、端の画素を使う。
    return ExtractHighlight(sceneColor.Load(int3(clamp(pixel, int2(0, 0), lastPixel), 0)).rgb);
}

float3 CalculateBloom(int2 pixel, int2 lastPixel, float3 centerColor) {
    // 近いサンプルに大きな重みを置き、描画済みの輝点を一度のCSで周囲に広げる。
    const int outer = max(1, int(round(bloomRadius)));
    const int inner = max(1, outer / 2);
    const int diagonal = max(1, int(round(bloomRadius * 0.70710678f)));
    float3 bloom = ExtractHighlight(centerColor) * 4.0f;
    bloom += 2.0f * (SampleHighlight(pixel + int2(inner, 0), lastPixel)
        + SampleHighlight(pixel - int2(inner, 0), lastPixel)
        + SampleHighlight(pixel + int2(0, inner), lastPixel)
        + SampleHighlight(pixel - int2(0, inner), lastPixel));
    bloom += SampleHighlight(pixel + int2(outer, 0), lastPixel)
        + SampleHighlight(pixel - int2(outer, 0), lastPixel)
        + SampleHighlight(pixel + int2(0, outer), lastPixel)
        + SampleHighlight(pixel - int2(0, outer), lastPixel)
        + SampleHighlight(pixel + int2(diagonal, diagonal), lastPixel)
        + SampleHighlight(pixel + int2(-diagonal, diagonal), lastPixel)
        + SampleHighlight(pixel + int2(diagonal, -diagonal), lastPixel)
        + SampleHighlight(pixel - int2(diagonal, diagonal), lastPixel);
    return bloom * (1.0f / 20.0f);
}

[numthreads(8, 8, 1)]
void main(uint3 dispatchThreadId : SV_DispatchThreadID) {
    uint width, height;
    outputTexture.GetDimensions(width, height);
    // 画像サイズが8の倍数でなくても、端のスレッドから範囲外にアクセスしない。
    if (dispatchThreadId.x >= width || dispatchThreadId.y >= height) {
        return;
    }

    const int2 pixel = int2(dispatchThreadId.xy);
    const uint2 imageSize = uint2(width, height);
    int2 samplePixel = pixel;
    if (pixelBlockSize > 1u) {
        // 画面端の小さなブロックも、その範囲内の中央画素で代表させる。
        const uint2 blockOrigin = dispatchThreadId.xy / pixelBlockSize * pixelBlockSize;
        const uint2 blockExtent = min(uint2(pixelBlockSize, pixelBlockSize), imageSize - blockOrigin);
        samplePixel = int2(blockOrigin + blockExtent / 2u);
    }
    // フォグ・ブルーム・ビネットも同じ座標で求め、ブロックの中の色を揃える。
    float4 color = sceneColor.Load(int3(samplePixel, 0));
    if (bloomIntensity > 0.0f) {
        color.rgb += CalculateBloom(samplePixel, int2(imageSize) - 1, color.rgb) * bloomIntensity;
    }
    if (fogEnabled > 0.0f) {
        // G-bufferのwが0の画素は空や背景。距離のある3Dピクセルだけ霧をかける。
        const float4 position = worldPosition.Load(int3(samplePixel, 0));
        if (position.w != 0.0f) {
            const float distanceToCamera = length(position.xyz - cameraPosition);
            const float fogAmount = smoothstep(0.0f, 1.0f, (distanceToCamera - fogStart) / fogRange);
            color.rgb = lerp(color.rgb, fogColor, fogAmount);
        }
    }
    if (vignetteIntensity > 0.0f) {
        // 画面中央を0、四隅を1として、暗くなる範囲を解像度に依存させない。
        const float2 centerOffset = (float2(samplePixel) + 0.5f) / float2(width, height) * 2.0f - 1.0f;
        const float radius = length(centerOffset) * 0.70710678f;
        color.rgb *= 1.0f - smoothstep(vignetteStart, 1.0f, radius) * vignetteIntensity;
    }
    if (maxOutlineWidth > 0u) {
        // ピクセル化の代表座標から独立させ、設定した幅を描画先のピクセル数で適用する。
        color.rgb = ApplyDepthOutline(pixel, int2(imageSize) - 1, color.rgb);
    }
    outputTexture[pixel] = color;
}
