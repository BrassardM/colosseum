#version 460
in float v_life;
in float v_color;
out vec4 frag_color;

const vec3 COLOR = vec3(0.052, 0.405, 0.301);
const vec3 COLOR_2 = vec3(0.077, 0.600, 0.445);
const float INTENSITY = 0.5f;

void main() {
	vec2 d = gl_PointCoord * 2.0 - 1.0;
	float r = dot(d, d);
	if (r > 1.0) discard; // circle not square
	float a = 1.0 - r;
	float fade = pow(sin(v_life * 3.14159265),2.0f);
	vec3 color = mix(COLOR, COLOR_2, v_color);
	frag_color = vec4(color * a * a * INTENSITY * fade, 1.0f);
}