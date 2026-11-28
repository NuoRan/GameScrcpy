#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 area;
    vec4 faceRect;
    float faceRadius;
    vec4 shadeRect;
    float shadeRadius;
    float sigma;
    vec4 tint;
};

const int rowSamples = 8;

float roundedBox(vec2 point, vec4 box, float radius)
{
    vec2 halfSize = box.zw * 0.5;
    vec2 q = abs(point - (box.xy + halfSize)) - halfSize + vec2(radius);
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius;
}

float erfApprox(float x)
{
    float xx = x * x;
    float a = 0.147;
    return sign(x) * sqrt(1.0 - exp(-xx * (1.2732395 + a * xx) / (1.0 + a * xx)));
}

float rowCoverage(float x, float y, vec2 halfSize, float radius)
{
    float intoCorner = min(halfSize.y - radius - abs(y), 0.0);
    float reach = halfSize.x - radius + sqrt(max(0.0, radius * radius - intoCorner * intoCorner));
    float scale = 0.70710678 / sigma;
    return 0.5 * (erfApprox((x + reach) * scale) - erfApprox((x - reach) * scale));
}

void main()
{
    vec2 point = qt_TexCoord0 * area;
    vec2 halfSize = shadeRect.zw * 0.5;
    vec2 local = point - (shadeRect.xy + halfSize);
    float low = max(local.y - halfSize.y, -3.0 * sigma);
    float high = min(local.y + halfSize.y, 3.0 * sigma);
    float shade = 0.0;
    if (high > low) {
        float stride = (high - low) / float(rowSamples);
        for (int i = 0; i < rowSamples; ++i) {
            float t = low + (float(i) + 0.5) * stride;
            shade += rowCoverage(local.x, local.y - t, halfSize, shadeRadius) * exp(-0.5 * t * t / (sigma * sigma));
        }
        shade *= stride * 0.39894228 / sigma;
    }
    float outside = clamp(roundedBox(point, faceRect, faceRadius) + 0.5, 0.0, 1.0);
    fragColor = tint * (shade * outside * qt_Opacity);
}
