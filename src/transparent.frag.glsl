#version 460
layout(binding = 0) uniform sampler2D u_depth;

in vec2 v_uv;
in vec3 v_normal;
in vec3 v_world_pos;
out vec4 frag_color;

layout(location = 1) uniform vec3  u_camera_pos;
layout(location = 2) uniform float u_time;

const vec3 COLOR = vec3(0.3f, 0.5f, 1.0f);
const float HEX_SCALE = 12.0f;
const float SQRT_THREE = 1.7320508;
const float INTENSITY = 1.0f;

const float NEAR = 0.1f;
const float FAR = 1000.0f;

const float GLOW_WIDTH = 0.5f;
const float GLOW_BASE = 0.003f;

float hash21(vec2 p) {
	vec3 p3 = fract(vec3(p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

float linear_depth(float d) {
	float z = d * 2.0 - 1.0;
	return 2.0 * NEAR * FAR / (FAR + NEAR - z * (FAR - NEAR)); // undoes perspective
}

void main()
{
	vec3 n = normalize(v_normal);
	vec3 v = normalize(u_camera_pos - v_world_pos);
	float rim = pow(1.0f - abs(dot(n, v)), 5.0f); // fresnel rim

	float scene = linear_depth(texelFetch(u_depth, ivec2(gl_FragCoord.xy), 0).r);
	float self = linear_depth(gl_FragCoord.z);
	float gap = scene - self;
	float intersect = 1.0 - smoothstep(0.0, GLOW_WIDTH, gap);

	float glow = rim * 0.7 + intersect * 2.0f + GLOW_BASE;
	frag_color = vec4(COLOR * glow * INTENSITY, 1.0);
}