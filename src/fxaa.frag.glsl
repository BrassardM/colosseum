#version 460
// Timothy Lottes FXAA console
// https://www.geeks3d.com/20110405/fxaa-fast-approximate-anti-aliasing-demo-glsl-opengl-test-radeon-geforce/3/
layout(binding = 0) uniform sampler2D u_ldr;


in vec2 v_uv;
out vec4 frag_color;

const float SPAN_MAX = 8.0;
const float REDUCE_MUL = 1.0 / 8.0;
const float REDUCE_MIN = 1.0 / 128.0;

float luma(vec3 rgb) { return sqrt(dot(rgb, vec3(0.299, 0.587, 0.114))); } // sqrt because srgb and that random vec is just perceptual weights of colors for brightness

void main() {
    vec2 iss = 1.0f / vec2(textureSize(u_ldr, 0));

    vec3 rgb_c = texture(u_ldr, v_uv).rgb;
    vec3 rgb_00 = texture(u_ldr, v_uv + vec2(-1.0f, -1.0f) * iss).rgb;
    vec3 rgb_01 = texture(u_ldr, v_uv + vec2(1.0f, -1.0f) * iss).rgb;
    vec3 rgb_10 = texture(u_ldr, v_uv + vec2(-1.0f, 1.0f) * iss).rgb;
    vec3 rgb_11 = texture(u_ldr, v_uv + vec2(1.0f, 1.0f) * iss).rgb;

    float luma_c = luma(rgb_c);
    float luma_00 = luma(rgb_00);
    float luma_01 = luma(rgb_01);
    float luma_10 = luma(rgb_10);
    float luma_11 = luma(rgb_11);

    float luma_min = min(luma_c, min(min(luma_00, luma_01), min(luma_10, luma_11)));
    float luma_max = max(luma_c, max(max(luma_00, luma_10), max(luma_01, luma_11)));

    // if this is an edge
    if (luma_max - luma_min < max(0.0312, luma_max * 0.125)) {
        frag_color = vec4(rgb_c, 1.0);
        return;
    }

    // what is the direction of the edge ? this is what calcs that
    vec2 dir;
    dir.x = -((luma_00 + luma_01) - (luma_10 + luma_11));
    dir.y = ((luma_00 + luma_10) - (luma_01 + luma_11));
    // how fart o blur along the edge average brightness x 1/8 with a min of 1/128
    float dir_reduce = max((luma_00 + luma_01 + luma_10 + luma_11) * 0.25 * REDUCE_MUL, REDUCE_MIN);
    float rcp_dir_min = 1.0 / (min(abs(dir.x), abs(dir.y)) + dir_reduce); // 1 / smallerst dir component for a steep edge result is large so the blur is stretched
    dir = clamp(dir * rcp_dir_min, vec2(-SPAN_MAX), vec2(SPAN_MAX)) * iss;

    vec3 rgb_a = 0.5 * (texture(u_ldr, v_uv + dir * (1.0 / 3.0 - 0.5)).rgb + texture(u_ldr, v_uv + dir * (2.0 / 3.0 - 0.5)).rgb); // short blur
    vec3 rgb_b = rgb_a * 0.5 + 0.25 * (texture(u_ldr, v_uv + dir * -0.5).rgb + texture(u_ldr, v_uv + dir * 0.5).rgb); // long blur
    float luma_b = luma(rgb_b);
    vec3 result = (luma_b < luma_min || luma_b > luma_max) ? rgb_a : rgb_b;
    frag_color = vec4(result, 1.0);
}