#version 460

layout(binding = 0) uniform sampler2D u_albedo_ao;
layout(binding = 1) uniform sampler2D u_normal_rough;
layout(binding = 2) uniform sampler2D u_emissive;
layout(binding = 3) uniform sampler2D u_depth;

layout(location = 0) uniform int   u_mode;
layout(location = 1) uniform float u_near;
layout(location = 2) uniform float u_far;

in vec2 v_uv;
out vec4 frag_color;

// correct perspective matrix
float linear_depth(float d)
{
    float z = d * 2.0 - 1.0;
    float dist = (2.0 * u_near * u_far) / (u_far + u_near - z * (u_far - u_near));
    return dist / u_far;
}


void main()
{
    vec4 a = texture(u_albedo_ao, v_uv);
    vec4 n = texture(u_normal_rough, v_uv);
    vec3 e = texture(u_emissive, v_uv).rgb;
    float d = texture(u_depth, v_uv).r;

    vec3 c;
    switch (u_mode) {
    case 0: c = a.rgb;               break;  // albedo
    case 1: c = vec3(a.a);           break;  // AO
    case 2: c = n.xyz * 0.5 + 0.5;   break;  // normal: [-1,1] -> [0,1] so it's visible
    case 3: c = vec3(n.a);           break;  // roughness
    case 4: c = e;                   break;  // emissive
    case 5: c = vec3(linear_depth(d)); break; // depth
    default: c = vec3(1, 0, 1);      break;  // magenta = invalid mode
    }
    frag_color = vec4(c, 1.0);
}
