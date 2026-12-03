#version 460
#include "sky.glsl"

layout(location = 0) uniform mat4  u_inv_view_proj;
layout(location = 1) uniform vec3  u_camera_pos;
layout(location = 2) uniform vec3  u_sun_dir;
layout(location = 3) uniform float u_time;

in vec2 v_uv;
out vec4 frag_color;

void main() {
	vec4 point = u_inv_view_proj * vec4(v_uv * 2.0f - 1.0f, 1.0f, 1.0f);
	vec3 dir = normalize(point.xyz/point.w - u_camera_pos);

	frag_color = vec4(sky(dir, u_sun_dir, u_time), 1.0f);
}