// Downsample/upsample filters from Jimenez, "Next Generation Post Processing
// in Call of Duty: Advanced Warfare" (SIGGRAPH 2014), following
// LearnOpenGL "Physically Based Bloom".
#version 460
layout(binding = 0) uniform sampler2D u_src;
layout(location = 0) uniform float u_radius;

in vec2 v_uv;
out vec3 frag_color;

const float BLOOM_MAX = 500.0;

vec3 fetch(vec2 uv)
{
    vec3 c = texture(u_src, uv).rgb;
    if (any(isnan(c)) || any(isinf(c))) return vec3(0.0);
    return min(c, vec3(BLOOM_MAX));
}

void main()
{
    float x = u_radius, y = u_radius;
    vec3 a = fetch(v_uv + vec2(-x, y));
    vec3 b = fetch(v_uv + vec2(0, y));
    vec3 c = fetch(v_uv + vec2(x, y));
    vec3 d = fetch(v_uv + vec2(-x, 0));
    vec3 e = fetch(v_uv);
    vec3 f = fetch(v_uv + vec2(x, 0));
    vec3 g = fetch(v_uv + vec2(-x, -y));
    vec3 h = fetch(v_uv + vec2(0, -y));
    vec3 i = fetch(v_uv + vec2(x, -y));

    frag_color = min((e * 4.0 + (b + d + f + h) * 2.0 + (a + c + g + i)) / 16.0, vec3(BLOOM_MAX));
}