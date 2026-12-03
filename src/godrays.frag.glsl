#version 460
layout(binding = 0) uniform sampler2D u_screen;
layout(binding = 1) uniform sampler2D u_depth;

layout(location = 0) uniform vec2 u_sun_uv;

const float THRESHOLD = 0.5f;

in vec2 v_uv;
out vec4 frag_color;

const int SAMPLES = 64;
const float DENSITY = 0.9;
const float DECAY = 0.9;
const float WEIGHT = 0.04;
const float INTENSITY = 0.2f;
const vec3 TINT = vec3(0.92f, 0.92f, 1.0f);

// Dave Hoskins hash without sine -> vec2 -> [0,1)
float hash21(vec2 p) {
	vec3 p3 = fract(vec3(p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

vec3 masked(vec2 uv) {
	if (texture(u_depth, uv).r < 1.0f) return vec3(0.0f); // geometry blocks
	return max(texture(u_screen, uv).rgb - THRESHOLD, 0.0f);
}

void main() {
	float j = hash21(gl_FragCoord.xy);
	vec2 delta = (v_uv - u_sun_uv) * DENSITY / float(SAMPLES);
	vec3 acc = vec3(0.0f);
	vec2 uv = v_uv - delta * j;
	float decay = 1.0f;
	for (int i = 0; i < SAMPLES; ++i) {
		uv -= delta;
		acc += masked(uv) * decay * WEIGHT;
		decay *= DECAY;
	}
	float fade = clamp(1.5f - length(u_sun_uv - 0.5f) * 2.0f, 0.0f, 1.0f);
	frag_color = vec4(acc * INTENSITY * TINT * fade, 1.0f);
}