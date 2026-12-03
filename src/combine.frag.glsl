#version 460
layout(binding = 0) uniform sampler2D u_godrays;

in vec2 v_uv;
out vec4 frag_color;

void main() {
	frag_color = vec4(texture(u_godrays, v_uv).rgb, 1.0);
}