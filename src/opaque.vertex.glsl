#version 460

layout(location = 0) in vec3 a_position;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in vec4 a_tangent;

layout(std430, binding = 0) readonly buffer Matrices { mat4 models[]; };

layout(location = 0) uniform mat4 u_view_proj;

out vec2 v_uv;
out vec3 v_normal;
out vec3 v_tangent;
out vec3 v_bitangent;
flat out uint v_layer;

const vec4 CLIP_PLANE = vec4(0.0, 1.0, 0.0, -(-0.65 - 0.05));

void main()
{
    mat4 model = models[gl_BaseInstance];
    mat3 nmat = mat3(model);

    v_normal = normalize(nmat * a_normal);
    v_tangent = normalize(nmat * a_tangent.xyz);
    v_bitangent = cross(v_normal, v_tangent) * a_tangent.w;

    v_uv = a_uv;
    v_layer = gl_BaseInstance;
    vec4 world = model * vec4(a_position, 1.0);
    gl_ClipDistance[0] = dot(world, CLIP_PLANE);
    gl_Position = u_view_proj * world;
}