#version 460
layout(binding = 0) uniform sampler2D u_hdr;
layout(binding = 1) uniform sampler2D u_bloom;

in vec2 v_uv;
out vec4 frag_color;

layout(location = 0) uniform int u_mode;
layout(location = 1) uniform float u_exposure;
layout(location = 2) uniform float u_temperature;
layout(location = 3) uniform float u_bloom_strength;

vec3 aces(vec3 x) // Academy Color Encoding System (color standard for film industry)
{
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0); // Krzysztof Narkowicz's fit its a real thing btw
}

vec3 reinhard(vec3 x) {
    return x / (x + 1.0);
}

vec3 hable_partial(vec3 x)
{
    const float A = 0.15, B = 0.50, C = 0.10, D = 0.20, E = 0.02, F = 0.30;
    return ((x * (A * x + C * B) + D * E) / (x * (A * x + B) + D * F)) - E / F;
}

vec3 hable(vec3 c)
{
    const float W = 11.2;
    vec3 curr = hable_partial(c * 2.0);
    vec3 white = hable_partial(vec3(W));
    return curr / white;
}

// temperature
vec3 white_balance(vec3 c, float t) {
    vec3 tint = vec3(1.0 + 0.2 * t, 1.0, 1.0 - 0.2 * t);
    tint /= dot(tint, vec3(0.2126, 0.7152, 0.0722)); // keeps brightness (dots to 1 if temps are 0 btw)
    return c * tint;
} 

void main()
{
    vec3 color = texture(u_hdr, v_uv).rgb;
    vec3 bloom = texture(u_bloom, v_uv).rgb;
    
    color = white_balance(color, u_temperature);
    color = mix(color, bloom, u_bloom_strength);
    color *= u_exposure;
    switch (u_mode) {
    case 0: color = reinhard(color); break;
    case 1: color = aces(color); break;
    case 2: color = hable(color); break;
    default : color = clamp(color, 0.0f, 1.0f); break;
    }
    
    
    frag_color = vec4(color, 1.0);
}
