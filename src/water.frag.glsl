#version 460
layout(binding = 0) uniform sampler2D u_reflection;
layout(binding = 1) uniform samplerCube u_sky;
layout(binding = 2) uniform sampler2DShadow u_shadow_map;
layout(binding = 3) uniform sampler2D u_sim;
layout(binding = 4) uniform samplerCubeArray u_probes; 

layout(location = 1) uniform vec3 u_camera_pos;
layout(location = 2) uniform vec2 u_screen_size;
layout(location = 3) uniform int u_use_probe;
layout(location = 4) uniform mat4 u_light_view_proj;
layout(location = 5) uniform vec3  u_sun_dir;
layout(location = 6) uniform mat3 u_view;

#include "lighting.glsl"

in vec2 v_uv;
in vec3 v_normal;
in vec3 v_world_pos;
out vec4 frag_color;

const vec3 SUN_COLOR = vec3(0.92f, 0.92f, 1.0f);
const float AMBIENT = 0.25f;
const float FALL_BOTTOM = -2.0f;
const float FADE_LEN = 1.5f;

const float WATER_SHADOW_STRENGTH = 0.74f; // 0 = no shadow, 1 = full
const float CELL = 28.0f / 512.0f; // 28 diameter over the 512 size of the texture
const float SIM_TEXEL = 1.0f / 512.0f;
const float DISTORT = 0.03f;
const float RIPPLE_SCALE = 4.0f;
const float RIPPLE_TRANS = 0.25f;

const vec3 SCATTER = vec3(0.001, 0.004, 0.020);	
const float TINT_SCALE = 0.011f;
const float TINT_SPEED = 0.021;

const float CREST_GAIN = 10.0f;
const float VEL_WEIGHT = 2.0;
const float CREST_BOOST = 0.5f;

const float WATER_ROUGHNESS = 0.1;


vec2 slope_at(vec2 xz) {
	vec2 uv = (xz + 14.0) / 28.0;
	float hr = texture(u_sim, uv + vec2(SIM_TEXEL, 0)).r;
	float hl = texture(u_sim, uv - vec2(SIM_TEXEL, 0)).r;
	float hf = texture(u_sim, uv + vec2(0, SIM_TEXEL)).r;
	float hb = texture(u_sim, uv - vec2(0, SIM_TEXEL)).r;
	return vec2(hr - hl, hf - hb) / (2.0 * CELL);
}

void main() {
	vec3 n = normalize(v_normal);
	vec3 v = normalize(u_camera_pos - v_world_pos);

	float fall = 1.0 - smoothstep(0.6, 0.95, n.y);
	float fade = smoothstep(FALL_BOTTOM, FALL_BOTTOM + FADE_LEN, v_world_pos.y);
	float alpha = mix(1.0, fade, fall);
	
	if (!gl_FrontFacing) {
		frag_color = vec4(0.0, 0.0, 0.0, alpha);
		return;
	}


	vec3 refl = environment_reflection(u_probes, u_sky, u_use_probe == 1,
		v_world_pos, reflect(-v, n), 0.0);

	vec2 slope = slope_at(v_world_pos.xz) * (1.0 - fall) * RIPPLE_SCALE;
	vec3 rn = normalize(vec3(-slope.x, 1.0, -slope.y)); // reflected normal
	rn = normalize(mix(rn, n, fall));

	vec3 sn = mix(rn, n, RIPPLE_TRANS); // super normal

	if (u_use_probe == 1) {
		vec2 off = (u_view * vec3(-slope.x, 0.0, -slope.y)).xy;
		vec2 refl_uv = gl_FragCoord.xy / u_screen_size + off * DISTORT;
		vec3 planar = texture(u_reflection, refl_uv).rgb;
		refl = mix(planar, refl, fall);
	}

	float f = 0.02 + 0.98 * pow(1.0 - max(dot(sn, v), 0.0), 5.0); // shlick fresnel
	vec3 body = SCATTER * sh_irradiance(sn) / PI;
	vec3 color = mix(body, refl, f);
	
	for (int i = 0; i < lights.length(); ++i) {
		vec3 l, radiance;
		if (!light_incoming(lights[i], v_world_pos, l, radiance)) continue;
		if (is_sun(lights[i])) {
			float shadow = mix(1.0, shadow_factor(u_shadow_map, u_light_view_proj, v_world_pos, n), WATER_SHADOW_STRENGTH);
			color += SCATTER / PI * max(dot(n, l), 0.0) * radiance * shadow;   // no glint
		}
		else {
			color += brdf(SCATTER, rn, v, l, WATER_ROUGHNESS) * radiance;     // spore/spot glints
		}
	}

	frag_color = vec4(color, alpha);
}