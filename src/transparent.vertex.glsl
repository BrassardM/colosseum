#version 460
layout(location = 0) in vec3 a_position;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec2 a_uv;

layout(std430, binding = 0) readonly buffer Matrices { mat4 models[]; };
layout(location = 0) uniform mat4 u_view_proj;

out vec2 v_uv;
out vec3 v_normal;
out vec3 v_world_pos;

void main() {
    mat4 model = models[gl_BaseInstance];
    vec4 world = model * vec4(a_position, 1.0);
    v_world_pos = world.xyz;
    v_normal = normalize(mat3(model) * a_normal);
    v_uv = a_uv;
    gl_Position = u_view_proj * world;
}