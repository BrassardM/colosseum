#version 460
layout(location = 0) uniform mat4 u_view_proj;
layout(location = 1) uniform float u_time;
layout(location = 2) uniform float u_point_scale;

const float LIFETIME = 10.0f;
const vec3 GRAVITY = vec3(0.0, -0.1, 0.0);
const float SIZE = 0.15f;

const vec3 ORIGIN = vec3(0.18, 8.95, -0.52);
const vec3 EMIT_DIR = normalize(vec3(0.02, -0.97, -0.25));
const float SPAWN_RADIUS = 4.4;

out float v_life;
out float v_color;

const vec4 CLIP_PLANE = vec4(0.0, 1.0, 0.0, -(-0.65 - 0.05));

// Jarzynski & Olano
uint pcg(uint v) {
	uint state = v * 747796405u + 2891336453u;
	uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
	return (word >> 22u) ^ word;
}

float to_unit(uint u) {
	return float(u >> 8) * (1.0 / 16777216.0); // [0,1)
}

void disc_axes(vec3 n, out vec3 a, out vec3 b) {
	a = normalize(cross(abs(n.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), n));
	b = cross(n, a);
}

void main() {
	uint id = uint(gl_VertexID);
	
	float time_offset = to_unit(pcg(id + 290));
	vec3 drift = vec3(to_unit(pcg(id + 4)), to_unit(pcg(id + 1205)), to_unit(pcg(id + 10000)));
	float cycle = u_time / LIFETIME + time_offset;
	float t = fract(cycle) * LIFETIME;
	uint gen = uint(cycle);
	v_life = t / LIFETIME;
	v_color = to_unit(pcg(id + 90));
	
	float spawn_angle = to_unit(pcg(id * 400 + gen * 6767));
	float spawn_rad = to_unit(pcg((id + 20) * 698 + gen * 6969));
	float angle = spawn_angle * 6.2831853;
	float rad = sqrt(spawn_rad) * SPAWN_RADIUS;
	vec3 a, b;
	disc_axes(EMIT_DIR, a, b);
	vec3 start = ORIGIN + (a * cos(angle) + b * sin(angle)) * rad;
	vec3 vel = (drift - 0.5f) * vec3(0.2, 0.5, 0.2f);
	vec3 p = start + vel * t + 0.5f * GRAVITY * t * t;
	gl_Position = u_view_proj * vec4(p, 1.0f);
	gl_PointSize = SIZE * u_point_scale / gl_Position.w;
	gl_ClipDistance[0] = dot(vec4(p, 1.0), CLIP_PLANE);
}