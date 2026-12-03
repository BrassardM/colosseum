#version 460

in vec2 v_uv;
in vec3 v_normal;
in vec3 v_tangent;
in vec3 v_bitangent;
flat in uint v_layer;

// same units as glBindTextureUnit in draw_opaque()
layout(binding = 0) uniform sampler2DArray u_albedo;
layout(binding = 1) uniform sampler2DArray u_normal;
layout(binding = 2) uniform sampler2DArray u_ao;
layout(binding = 3) uniform sampler2DArray u_roughness;
layout(binding = 4) uniform sampler2DArray u_emissive;

// same order as the formats passed to create_fb
layout(location = 0) out vec4 out_albedo_ao;
layout(location = 1) out vec4 out_normal_rough;
layout(location = 2) out vec3 out_emissive;

void main()
{
    vec3 uvl = vec3(v_uv, float(v_layer));

    vec3  albedo = texture(u_albedo, uvl).rgb;
    float ao = texture(u_ao, uvl).r;
    float roughness = texture(u_roughness, uvl).r;
    vec3  emissive = texture(u_emissive, uvl).rgb;

    // normal map: [0,1] -> [-1,1], then from tangent space to world space
    vec3 n_tex = texture(u_normal, uvl).xyz * 2.0 - 1.0;
    mat3 tbn = mat3(normalize(v_tangent), normalize(v_bitangent), normalize(v_normal));
    vec3 N = normalize(tbn * n_tex);

    out_albedo_ao = vec4(albedo, ao);
    out_normal_rough = vec4(N, roughness);
    out_emissive = emissive;
}