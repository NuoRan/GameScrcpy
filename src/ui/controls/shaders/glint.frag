#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 area;
    float radius;
    float angle;
    float reach;
    vec4 tint;
};

float roundedBox(vec2 point, vec2 size, float corner)
{
    vec2 q = abs(point - size * 0.5) - size * 0.5 + vec2(corner);
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - corner;
}

void main()
{
    vec2 point = qt_TexCoord0 * area;
    float edge = roundedBox(point, area, min(radius, min(area.x, area.y) * 0.5));
    float ring = clamp(0.5 - edge, 0.0, 1.0) - clamp(-0.5 - edge, 0.0, 1.0);
    vec2 direction = vec2(sin(angle), -cos(angle));
    float length = abs(area.x * direction.x) + abs(area.y * direction.y);
    float along = dot(point - area * 0.5, direction) / max(length, 1.0) + 0.5;
    float strength = clamp(1.0 - along / reach, 0.0, 1.0);
    fragColor = tint * (ring * strength * qt_Opacity);
}
