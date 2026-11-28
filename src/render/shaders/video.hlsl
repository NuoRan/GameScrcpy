// Draws one video picture into its content rectangle (PLAN 4.5), shrinking it with a filter as wide as each
// screen pixel and enlarging it with Catmull-Rom. Compiled by fxc at build time:
// vsMain, and psMain with NV12 (decoder surfaces: luma + interleaved chroma) or PLANAR (software
// pictures: luma, Cb and Cr planes) defined. With sharpen.x above 0 the scaled luma gets a clamped unsharp
// mask over its four neighbours; chroma is left as it is.

cbuffer Parameters : register(b0)
{
    float4 corners[4];
    float4 toRgb[3];
    float4 extra;
    float4 sharpen;
    float4 crop;
    float4 card;
    float4 rounding;
};

struct Vertex
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float2 local : TEXCOORD1;
};

Vertex vsMain(uint id : SV_VertexID)
{
    Vertex vertex;
    vertex.position = corners[id];
    vertex.uv = (crop.xy + float2(id & 1, id >> 1) * crop.zw) * extra.yz;
    vertex.local = float2(id & 1, id >> 1);
    return vertex;
}

Vertex vsFullScreen(uint id : SV_VertexID)
{
    Vertex vertex;
    const float2 uv = float2((id << 1) & 2, id & 2);
    vertex.position = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    vertex.uv = uv;
    vertex.local = uv;
    return vertex;
}

SamplerState bilinear : register(s0);

float cardAlpha(float2 across)
{
    if (rounding.y < 0.5) {
        return 1.0;
    }
    const float2 at = card.xy + across * rounding.zw;
    const float2 halfSize = card.zw * 0.5;
    const float radius = min(rounding.x, min(halfSize.x, halfSize.y));
    const float2 offset = abs(at - (card.xy + halfSize)) - (halfSize - radius);
    const float distance = length(max(offset, float2(0.0, 0.0))) + min(max(offset.x, offset.y), 0.0) - radius;
    const float edge = max(fwidth(distance), 0.0001);
    return 1.0 - smoothstep(-edge, edge, distance);
}

#if defined(COPY)
Texture2D<float4> image : register(t0);

float4 psCopy(Vertex input) : SV_Target
{
    const float alpha = extra.x * cardAlpha(input.local);
    return float4(image.Sample(bilinear, input.uv).rgb * alpha, alpha);
}
#else
Texture2DArray<float> luma : register(t0);
#if defined(NV12)
Texture2DArray<float2> chroma : register(t1);
#else
Texture2DArray<float> cb : register(t1);
Texture2DArray<float> cr : register(t2);
#endif

float2 texelSize()
{
    return float2(sharpen.y, sharpen.z);
}

float2 pictureUv(float2 uv)
{
    return clamp(uv, 0.5 * texelSize(), extra.yz - 0.5 * texelSize());
}

float lumaPoint(float2 uv)
{
    return luma.SampleLevel(bilinear, float3(pictureUv(uv), 0.0), 0.0);
}

float2 chromaPoint(float2 uv)
{
    const float2 texel = 2.0 * texelSize();
    const float3 at = float3(clamp(uv, 0.5 * texel, extra.yz - 0.5 * texel), 0.0);
#if defined(NV12)
    return chroma.SampleLevel(bilinear, at, 0.0);
#else
    return float2(cb.SampleLevel(bilinear, at, 0.0), cr.SampleLevel(bilinear, at, 0.0));
#endif
}

float4 binomial(int count)
{
    if (count <= 1) {
        return float4(1.0, 0.0, 0.0, 0.0);
    }
    if (count == 2) {
        return float4(0.5, 0.5, 0.0, 0.0);
    }
    if (count == 3) {
        return float4(0.25, 0.5, 0.25, 0.0);
    }
    return float4(0.125, 0.375, 0.375, 0.125);
}

float weightAt(float4 weights, int index)
{
    return index == 0 ? weights.x : index == 1 ? weights.y : index == 2 ? weights.z : weights.w;
}

float shrinkLuma(float2 uv, float2 delta)
{
    const float2 footprint = delta / texelSize();
    const int count = (int)clamp(ceil(max(footprint.x, footprint.y) / 1.5), 2.0, 4.0);
    const float4 weights = binomial(count);
    const float2 spacing = delta / float(count);
    const float2 center = pictureUv(uv);
    float total = 0.0;
    for (int j = 0; j < 4; ++j) {
        if (j >= count) {
            break;
        }
        const float weightY = weightAt(weights, j);
        for (int i = 0; i < 4; ++i) {
            if (i >= count) {
                break;
            }
            const float2 offset =
                float2(float(i) - float(count - 1) * 0.5, float(j) - float(count - 1) * 0.5) * spacing;
            total += lumaPoint(center + offset) * weightAt(weights, i) * weightY;
        }
    }
    return total;
}

float cubicLuma(float2 uv)
{
    const float2 textureSize = 1.0 / texelSize();
    const float2 visible = extra.yz * textureSize;
    const float2 position = uv * textureSize;
    const float2 first = floor(position - 0.5) + 0.5;
    const float2 fraction = position - first;
    const float2 w0 = fraction * (-0.5 + fraction * (1.0 - 0.5 * fraction));
    const float2 w1 = 1.0 + fraction * fraction * (-2.5 + 1.5 * fraction);
    const float2 w2 = fraction * (0.5 + fraction * (2.0 - 1.5 * fraction));
    const float2 w3 = fraction * fraction * (-0.5 + 0.5 * fraction);
    const float2 w12 = w1 + w2;
    const float2 low = float2(0.5, 0.5);
    const float2 high = visible - 0.5;
    const float2 at0 = clamp(first - 1.0, low, high) / textureSize;
    const float2 at12 = clamp(first + w2 / w12, low, high) / textureSize;
    const float2 at3 = clamp(first + 2.0, low, high) / textureSize;
    float total = 0.0;
    total += lumaPoint(float2(at0.x, at0.y)) * w0.x * w0.y;
    total += lumaPoint(float2(at12.x, at0.y)) * w12.x * w0.y;
    total += lumaPoint(float2(at3.x, at0.y)) * w3.x * w0.y;
    total += lumaPoint(float2(at0.x, at12.y)) * w0.x * w12.y;
    total += lumaPoint(float2(at12.x, at12.y)) * w12.x * w12.y;
    total += lumaPoint(float2(at3.x, at12.y)) * w3.x * w12.y;
    total += lumaPoint(float2(at0.x, at3.y)) * w0.x * w3.y;
    total += lumaPoint(float2(at12.x, at3.y)) * w12.x * w3.y;
    total += lumaPoint(float2(at3.x, at3.y)) * w3.x * w3.y;
    return total;
}

float scaledLuma(float2 uv, float2 delta)
{
    const float2 footprint = delta / texelSize();
    const float span = max(footprint.x, footprint.y);
    float result = 0.0;
    [branch] if (span > 1.2) {
        result = shrinkLuma(uv, delta);
    } else if (span < 0.8) {
        result = cubicLuma(pictureUv(uv));
    } else {
        result = lumaPoint(uv);
    }
    return result;
}

float lumaAt(float2 uv, float2 delta)
{
    float y = scaledLuma(uv, delta);
    [branch] if (sharpen.x > 0.0) {
        const float2 step = max(texelSize(), delta);
        const float left = scaledLuma(uv - float2(step.x, 0.0), delta);
        const float right = scaledLuma(uv + float2(step.x, 0.0), delta);
        const float up = scaledLuma(uv - float2(0.0, step.y), delta);
        const float down = scaledLuma(uv + float2(0.0, step.y), delta);
        const float lowest = min(y, min(min(left, right), min(up, down)));
        const float highest = max(y, max(max(left, right), max(up, down)));
        const float blur = (left + right + up + down) * 0.25;
        y = clamp(y + sharpen.x * 2.0 * (y - blur), lowest, highest);
    }
    return y;
}

float2 scaledChroma(float2 uv, float2 delta)
{
    const float2 footprint = 0.5 * delta / texelSize();
    const float span = max(footprint.x, footprint.y);
    float2 total = float2(0.0, 0.0);
    [branch] if (span > 1.2) {
        const int count = (int)clamp(ceil(span / 1.5), 1.0, 2.0);
        const float4 weights = binomial(count);
        const float2 spacing = delta / float(count);
        const float2 center = pictureUv(uv);
        for (int j = 0; j < 2; ++j) {
            if (j >= count) {
                break;
            }
            const float weightY = weightAt(weights, j);
            for (int i = 0; i < 2; ++i) {
                if (i >= count) {
                    break;
                }
                const float2 offset =
                    float2(float(i) - float(count - 1) * 0.5, float(j) - float(count - 1) * 0.5) * spacing;
                total += chromaPoint(center + offset) * weightAt(weights, i) * weightY;
            }
        }
    } else {
        total = chromaPoint(uv);
    }
    return total;
}

float4 psMain(Vertex input) : SV_Target
{
    const float2 delta = max(abs(ddx(input.uv)), abs(ddy(input.uv)));
    const float3 yuv = float3(lumaAt(input.uv, delta), scaledChroma(input.uv, delta));
    const float3 rgb = saturate(float3(dot(toRgb[0].xyz, yuv) + toRgb[0].w,
                                       dot(toRgb[1].xyz, yuv) + toRgb[1].w,
                                       dot(toRgb[2].xyz, yuv) + toRgb[2].w));
    const float alpha = extra.x * cardAlpha(input.local);
    return float4(rgb * alpha, alpha);
}
#endif
