#version 460
layout(binding = 0) uniform samplerCube u_cubemap;

layout(location = 0) uniform mat4  u_inv_view_proj;
layout(location = 1) uniform vec3  u_camera_pos;

in vec2 v_uv;

out vec4 frag_color;

void main() {
	vec4 point = u_inv_view_proj * vec4(v_uv * 2.0f - 1.0f, 1.0f, 1.0f);
	vec3 dir = normalize(point.xyz/point.w - u_camera_pos);

	frag_color = vec4(texture(u_cubemap, dir).rgb, 1.0);
}