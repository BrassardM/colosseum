#version 460
layout(local_size_x = 8, local_size_y = 8, local_size_z = 8) in;
layout(binding = 0, r8) uniform writeonly image3D u_out;


float hash31(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.zyx + 31.32);
    return fract((p.x + p.y) * p.z);
}

const float SIZE = 128.0;
const float PERIOD = 16.0;

#define H(o) hash31(mod(i + o, PERIOD))

// generated function
float tiled_noise(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(H(vec3(0, 0, 0)), H(vec3(1, 0, 0)), f.x),
        mix(H(vec3(0, 1, 0)), H(vec3(1, 1, 0)), f.x), f.y),
        mix(mix(H(vec3(0, 0, 1)), H(vec3(1, 0, 1)), f.x),
            mix(H(vec3(0, 1, 1)), H(vec3(1, 1, 1)), f.x), f.y), f.z);
}


void main()
{
    ivec3 texel = ivec3(gl_GlobalInvocationID);
    vec3 p = (vec3(texel) + 0.5) / SIZE * PERIOD;
    imageStore(u_out, texel, vec4(tiled_noise(p)));
}