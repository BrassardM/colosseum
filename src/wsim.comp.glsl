#version 460
layout(local_size_x = 16, local_size_y = 16) in;
layout(binding = 0, rgba16f) readonly uniform image2D u_prev;
layout(binding = 1, rgba16f) writeonly uniform image2D u_next;
// r = height
// g = vertical velocity
// b = NATHAN
// a = NATHAN

layout(location = 0) uniform int u_poke_count;
layout(location = 1) uniform vec4 u_pokes[16];

const int SIZE = 512;
const float EXTENT = 28.0f; // diameter of 28
const float CELL = EXTENT / float(SIZE); // pixel = cell

const float WAVE_SPEED = 0.25f;
const float DAMPING = 0.995f;
const float SETTLE = 0.999f;

const float INNER_R = 6.28f;
const float OUTER_R = 13.5f;
const float ABSORB_WIDTH = 0.5;

float height_at(ivec2 p) {
	return imageLoad(u_prev, clamp(p, ivec2(0), ivec2(SIZE - 1))).r;
}

void main() {
	ivec2 p = ivec2(gl_GlobalInvocationID.xy); // work group id * group size + local invocation id
	if (p.x >= SIZE || p.y >= SIZE) return;

	vec2 world = (vec2(p) + 0.5f) * CELL - EXTENT * 0.5f; // world pos
	float r = length(world);
	
	if (r < INNER_R || r > OUTER_R + ABSORB_WIDTH) {
		imageStore(u_next, p, vec4(0.0f));
		return;
	}

	vec4 c = imageLoad(u_prev, p);
	float h = c.r;
	float vel = c.g;

	// wave sim (each celll is pulled toward the average height of its 4 neighbors)
	float lap = height_at(p + ivec2(1, 0)) + height_at(p + ivec2(0, 1)) + 
		height_at(p - ivec2(1, 0)) + height_at(p - ivec2(0, 1)) - 4.0f * h;
	vel += lap * WAVE_SPEED;

	// impulses
	for (int i = 0; i < u_poke_count; ++i) {
		float f = max(1.0f - length(world - u_pokes[i].xy) / u_pokes[i].z, 0.0f);
		vel -= u_pokes[i].w * f * f; // smooth falloff (f * f)
	}

	float edge = smoothstep(OUTER_R, OUTER_R + ABSORB_WIDTH, r);
	vel *= mix(DAMPING, 0.85, edge);
	h = (h + vel) * mix(SETTLE, 0.85f, edge);

	imageStore(u_next, p, vec4(h, vel, 0.0f, 0.0f));
}