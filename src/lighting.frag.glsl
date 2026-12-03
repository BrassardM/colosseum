#version 460
layout(binding = 0) uniform sampler2D u_albedo_ao;        // GB: albedo.rgb + AO
layout(binding = 1) uniform sampler2D u_normal_rough;     // GB: world normal.xyz + roughness
layout(binding = 2) uniform sampler2D u_emissive;         // GB: emissive.rgb
layout(binding = 3) uniform sampler2D u_depth;            // GB depth (from the D32F_S8 texture)
layout(binding = 4) uniform samplerCubeArray u_probes;    // probes
layout(binding = 5) uniform samplerCube u_sky_cube;       // static sky cube
layout(binding = 6) uniform sampler2DShadow u_shadow_map; // shadow map

layout(location = 0) uniform mat4 u_inv_view_proj;
layout(location = 1) uniform vec3 u_camera_pos;
layout(location = 2) uniform int u_use_probes;
layout(location = 3) uniform mat4 u_light_view_proj;
#include "lighting.glsl"

in vec2 v_uv;
out vec4 frag_color;

// constants (if that wasnt obvious LOL)
const float SHADOW_STRENGTH = 0.6f;

vec3 get_world_position(vec2 uv, float depth) {
	// ndc is normalized device coords btw [-1,1]
	vec4 ndc = vec4(uv * 2.0f - 1.0f, depth * 2.0 - 1.0, 1.0); // uv is x y and depth is z w is 1
	vec4 world = u_inv_view_proj * ndc;
	return world.xyz / world.w;
}


void main()
{
    float depth = texture(u_depth, v_uv).r;
	
	if (depth >= 1.0) discard;

	
	vec4 albedo_ao = texture(u_albedo_ao, v_uv);
	vec4 normal_roughness = texture(u_normal_rough, v_uv);
	vec3 emissive = texture(u_emissive, v_uv).xyz;
	

	vec3 albedo = albedo_ao.rgb;
	float ao = albedo_ao.a;
	vec3 normal = normalize(normal_roughness.xyz);
	float roughness = clamp(normal_roughness.w, 0.04f, 1.0f); // 0 roughness breaks GGX
	
	vec3 world_position = get_world_position(v_uv, depth);
	vec3 view_direction = normalize(u_camera_pos - world_position);
	
	vec3 color = vec3(0.0f); // will be accumulated into this
	
	// light loop W
	for (int i = 0; i < lights.length(); ++i) {
		vec3 light_direction, radiance;
		if (!light_incoming(lights[i], world_position, light_direction, radiance)) continue;
		float shadow = is_sun(lights[i]) ? mix(1.0, shadow_factor(u_shadow_map, u_light_view_proj, world_position, normal), SHADOW_STRENGTH) : 1.0;

		color += brdf(albedo, normal, view_direction, light_direction, roughness) * radiance * shadow; // brdf calculates how the shit reflects the light
	}
	
	vec3 reflection = reflect(-view_direction, normal);
	float ndotv = max(dot(normal, view_direction), 0.0f); // for fresnel factor
	vec3 br = vec3(0.04f); // base reflectivity
	vec3 er = br + (max(vec3(1.0f - roughness), br) - br) * pow(1.0f - ndotv, 5.0f); 
	// environment reflectivity : fresnel schlick roughness to make sure roughness counter balances fresnel reflectivity at grazing angles

	vec3 spec_env = environment_reflection(u_probes, u_sky_cube, u_use_probes == 1, world_position, reflection, roughness);
	vec3 diff_env = sh_irradiance(normal) * (albedo / PI);

	color += (er * spec_env + (1.0 - er) * diff_env) * ao; // Lambert is albedo / pi
	color += emissive;
	
	frag_color = vec4(color, 1.0);
}