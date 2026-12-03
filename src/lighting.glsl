const float PI = 3.14159265; // i can recite 25 decimals of pi by heart for some reason bc i was bored in 3rd grade : 3.1415926535897932384626433
const float PROBE_MAX_MIP = 8.0;

struct Light {
	vec4 position_radius;    // xyz = position,  w = radius
	vec4 color_brightness;   // rgb = colour,    a = brightness
	vec4 direction_type;     // xyz = direction, w = type (0 point, 1 spot, 2 directional)
	vec4 spot_angles;        // x = cos(inner),  y = cos(outer)
};

layout(std430, binding = 0) readonly buffer SH { vec4 sh[9]; };
layout(std430, binding = 1) readonly buffer Lights { Light lights[]; };

struct Probe {
	vec4 capture_influence;   // xyz = capture position / centre, w = radius
	vec4 proxy; // 
};

layout(std430, binding = 2) readonly buffer Probes { Probe probes[]; };


// Bidirectional Reflectance Distribution Function
float ggx(float d_nh, float roughness) { // calcs how many microfacets are in h based on normal distribution
	float a = roughness * roughness; // makes roughness feel linear
	float a2 = a * a;
	float d = d_nh * d_nh * (a2 - 1.0f) + 1.0f;
	return a2 / (PI * d * d); // pi is so the PDF integrates to 1 (as is required with density functions)
}

float geometry_smith(float d_nv, float d_nl, float roughness) {
	float k = (roughness + 1.0) * (roughness + 1.0) / 8.0;
	float gv = d_nv / (d_nv * (1.0 - k) + k);
	float gl = d_nl / (d_nl * (1.0 - k) + k);
	return gv * gl;
}

// cartesian real spherical harmonics
// polynomial is https://graphics.stanford.edu/papers/envmap/envmap.pdf page 2 btw
void sh_basis(vec3 n, out float p[9]) {
	p[0] = 0.282095;
	p[1] = 0.488603 * n.y;
	p[2] = 0.488603 * n.z;
	p[3] = 0.488603 * n.x;
	p[4] = 1.092548 * n.x * n.y;
	p[5] = 1.092548 * n.y * n.z;
	p[6] = 0.315392 * (3.0 * n.z * n.z - 1.0);
	p[7] = 1.092548 * n.x * n.z;
	p[8] = 0.546274 * (n.x * n.x - n.y * n.y);
}

vec3 sh_irradiance(vec3 normal) {
	float p[9];
	sh_basis(normal, p);
	const float a0 = PI; // how much of band 0 harmonic is kept
	const float a1 = 2.0f * PI / 3.0f; // how much of the band 1 is kept
	const float a2 = PI / 4.0f; // how much much of the band 2 is kept
	vec3 e = a0 * sh[0].rgb * p[0];
	for (int i = 1; i < 4; ++i) e += a1 * sh[i].rgb * p[i];
	for (int i = 4; i < 9; ++i) e += a2 * sh[i].rgb * p[i];
	return max(e, vec3(0.0));
}

vec3 brdf(vec3 albedo, vec3 normal, vec3 view_direction, vec3 light_direction, float roughness) {
	vec3 half_vector = normalize(view_direction + light_direction);
	// d_ is dot product FYI
	float d_normal_light = max(dot(normal, light_direction), 0.0f);
	float d_normal_view = max(dot(normal, view_direction), 0.0f);
	float d_normal_half = max(dot(normal, half_vector), 0.0f);
	float d_view_half = max(dot(view_direction, half_vector), 0.0f);
	vec3 base_reflectivity = vec3(0.04f); // non metal
	// fresnel
	vec3 fresnel = base_reflectivity + (1.0f - base_reflectivity) * pow(1.0 - d_view_half, 5.0f); // schlick's (terrible name btw) formula
	float density = ggx(d_normal_half, roughness);
	float geometry = geometry_smith(d_normal_view, d_normal_light, roughness);// caused by self shadowing (whatever that means LOL)

	vec3 specular = density * geometry * fresnel / (4.0 * max(d_normal_view, 1e-4) * max(d_normal_light, 1e-4)); // Cook-Torrance
	vec3 diffuse = (1.0 - fresnel) * albedo / PI; // Lambert

	return (diffuse + specular) * d_normal_light;
}

float probe_weight(Probe pr, vec3 p) {
	float d = length(p - pr.capture_influence.xyz) / pr.capture_influence.w;
	return clamp(1.0 - d, 0.0, 1.0) / pr.capture_influence.w;
}

// assumption behind a probe is that it is a sphere centered at proxy but captured at capture
vec3 probe_project(Probe pr, vec3 p, vec3 r) {
	vec3 o = p - pr.proxy.xyz;
	float b = dot(o, r);
	float c = dot(o, o) - pr.proxy.w * pr.proxy.w;
	float t = -b + sqrt(max(b * b - c, 0.0f));
	return (p + r * t) - pr.capture_influence.xyz;
}


vec3 environment_reflection(samplerCubeArray probe_cubes, samplerCube sky, bool use_probes, vec3 position, vec3 reflection, float roughness) {
	float mip = roughness * PROBE_MAX_MIP; // get the correct mip to use (amount of blur based on rougness)
	vec3 env = vec3(0.0f);
	float total = 0.0f;
	if (use_probes) {
		for (int i = 0; i < probes.length(); ++i) {
			float w = probe_weight(probes[i], position);
			if (w <= 0.0) continue;
			vec3 dir = probe_project(probes[i], position, reflection);
			env += textureLod(probe_cubes, vec4(dir, float(i)), mip).rgb * w;
			total += w;
		}
	}
	if (total > 0.0f) {
		return env / total;
	}
	return textureLod(sky, reflection, 0.0f).rgb;
}

float shadow_factor(sampler2DShadow shadow_map, mat4 light_vp, vec3 world_pos, vec3 normal) {
	vec3 p = world_pos + normal * 0.05f; // normal offset to kill acne
	vec4 ls = light_vp * vec4(p, 1.0f);
	vec3 uvz = ls.xyz / ls.w * 0.5f + 0.5f;
	if (uvz.z > 1.0) {
		return 1.0;
	}
	float s = 0.0f;
	vec2 texel = 1.0f / vec2(textureSize(shadow_map, 0));
	s += texture(shadow_map, vec3(uvz.xy + texel * vec2(-0.5, -0.5), uvz.z));
	s += texture(shadow_map, vec3(uvz.xy + texel * vec2(0.5, -0.5), uvz.z));
	s += texture(shadow_map, vec3(uvz.xy + texel * vec2(-0.5, 0.5), uvz.z));
	s += texture(shadow_map, vec3(uvz.xy + texel * vec2(0.5, 0.5), uvz.z));
	return s * 0.25;
}

bool is_sun(Light light) { return light.direction_type.w > 1.5; }

bool light_incoming(Light light, vec3 p, out vec3 l, out vec3 radiance) {
	float type = light.direction_type.w;
	float atten = 1.0;
	if (type > 1.5) {
		l = normalize(-light.direction_type.xyz);
	}
	else {
		vec3 to_light = light.position_radius.xyz - p;
		float dist = length(to_light);
		float radius = light.position_radius.w;
		if (dist > radius) return false;
		l = to_light / dist;
		float fo = 1.0 - dist / radius;
		atten = fo * fo;
		if (type > 0.5)
			atten *= smoothstep(light.spot_angles.y, light.spot_angles.x,
				dot(-l, normalize(light.direction_type.xyz)));
	}
	radiance = light.color_brightness.rgb * light.color_brightness.a * atten;
	return true;
}