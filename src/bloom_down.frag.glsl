// Downsample/upsample filters from Jimenez, "Next Generation Post Processing
// in Call of Duty: Advanced Warfare" (SIGGRAPH 2014), following
// LearnOpenGL "Physically Based Bloom".
#version 460
layout(binding = 0) uniform sampler2D u_src;
layout(location = 0) uniform vec2 u_src_texel;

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
    vec2 t = u_src_texel;
    vec3 a = fetch(v_uv + t * vec2(-2, 2));
    vec3 b = fetch(v_uv + t * vec2(0, 2));
    vec3 c = fetch(v_uv + t * vec2(2, 2));
    vec3 d = fetch(v_uv + t * vec2(-2, 0));
    vec3 e = fetch(v_uv);
    vec3 f = fetch(v_uv + t * vec2(2, 0));
    vec3 g = fetch(v_uv + t * vec2(-2, -2));
    vec3 h = fetch(v_uv + t * vec2(0, -2));
    vec3 i = fetch(v_uv + t * vec2(2, -2));
    vec3 j = fetch(v_uv + t * vec2(-1, 1));
    vec3 k = fetch(v_uv + t * vec2(1, 1));
    vec3 l = fetch(v_uv + t * vec2(-1, -1));
    vec3 m = fetch(v_uv + t * vec2(1, -1));

    frag_color = e * 0.125
        + (a + c + g + i) * 0.03125
        + (b + d + f + h) * 0.0625
        + (j + k + l + m) * 0.125;
}