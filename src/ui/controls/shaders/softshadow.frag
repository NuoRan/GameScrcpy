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

void main()
{
    vec2 point = qt_TexCoord0 * area;
    float shade = 0.5 - 0.5 * erfApprox(roundedBox(point, shadeRect, shadeRadius) / (1.4142136 * sigma));
    float outside = clamp(roundedBox(point, faceRect, faceRadius) + 0.5, 0.0, 1.0);
    fragColor = tint * (shade * outside * qt_Opacity);
}
