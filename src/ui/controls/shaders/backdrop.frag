#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float aspect;
    float grain;
    vec4 base;
    vec4 shadeTone;
    vec4 shadeAt;
    vec4 shadeValue;
    vec4 place0;
    vec4 turn0;
    vec4 tint0;
    vec4 place1;
    vec4 turn1;
    vec4 tint1;
    vec4 place2;
    vec4 turn2;
    vec4 tint2;
    vec4 place3;
    vec4 turn3;
    vec4 tint3;
    vec4 place4;
    vec4 turn4;
    vec4 tint4;
    vec4 place5;
    vec4 turn5;
    vec4 tint5;
};

vec3 lay(vec3 color, vec2 point, vec4 place, vec4 turn, vec4 tint)
{
    vec2 d = point - vec2(place.x * aspect, place.y);
    float u = (d.x * turn.x + d.y * turn.y) / place.z;
    float v = (-d.x * turn.y + d.y * turn.x) / place.w;
    float a = turn.z * exp(-(u * u + v * v));
    return color + (tint.rgb - color) * a;
}

float shadeOf(float y)
{
    if (y <= shadeAt.y) {
        float f = clamp((y - shadeAt.x) / (shadeAt.y - shadeAt.x), 0.0, 1.0);
        return shadeValue.x + (shadeValue.y - shadeValue.x) * f;
    }
    float f = clamp((y - shadeAt.y) / (shadeAt.z - shadeAt.y), 0.0, 1.0);
    return shadeValue.y + (shadeValue.z - shadeValue.y) * f;
}

float dither(vec2 pixel)
{
    vec2 p = pixel + grain * vec2(5.588238, 5.588238);
    return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))) - 0.5;
}

void main()
{
    vec2 point = vec2(qt_TexCoord0.x * aspect, qt_TexCoord0.y);
    vec3 color = base.rgb;
    color = lay(color, point, place0, turn0, tint0);
    color = lay(color, point, place1, turn1, tint1);
    color = lay(color, point, place2, turn2, tint2);
    color = lay(color, point, place3, turn3, tint3);
    color = lay(color, point, place4, turn4, tint4);
    color = lay(color, point, place5, turn5, tint5);
    float s = shadeValue.w * shadeOf(qt_TexCoord0.y);
    color = color + (shadeTone.rgb - color) * s;
    color = clamp(color + dither(gl_FragCoord.xy) / 255.0, 0.0, 1.0);
    fragColor = vec4(color, 1.0) * qt_Opacity;
}
