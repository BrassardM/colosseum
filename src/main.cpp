#include <cstddef>
#include <cstdint>

#include <array>
#include <cmath>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cfloat>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <imgui/imgui.h>

#include <ext/OpenGLApplication.hpp>

#include "object.h"
#include "shader.h"
#include "vp.h"
#include "fb.h"
#include "lights.h"
#include "particles.h"
#include "fs.h"
#include "wsim.h"


#define CHECK_GL_ERROR printGLError(__FILE__, __LINE__)

using namespace gl;
using namespace glm;

GLuint opaque_shader = 0;
GLuint transparent_shader = 0;
GLuint lighting_shader = 0;
GLuint sky_shader = 0;
GLuint debug_shader = 0;
GLuint tonemap_shader = 0;
GLuint bloom_up_shader = 0;
GLuint bloom_down_shader = 0;
GLuint cubemap_sky_shader = 0;
GLuint godrays_shader = 0;
GLuint combine_shader = 0;
GLuint fxaa_shader = 0;
GLuint water_shader = 0;
fb gbuffer;
fb godrays;
fb ldr;
bool debug = false;
int dbg_mode = 0;
int tmp_mode = 0;
GLuint lights_ssbo;
double current_time = 0.0f;
fb hdr;
float exposure = 2.2f;
float temperature = -0.5f; // -1 for cold, 1 for hot
float fov = 70.0f;
bool noclip = false;
glm::vec3 sundir = glm::normalize(glm::vec3(-0.4f, -1.0f, -0.3f));
std::vector<fb> bloom;
const size_t BLOOM_LEVELS = 5;
float bloom_radius = 0.005f;
float bloom_strength = 0.04f;
bool static_sky = false;
bool render_godrays = true;
bool fxaa = true;
int particle_count = 200;
float particle_size;
bool mad_particles = false;
bool show_ui = true;
float nuke_radius = 1.5f;
float nuke_strength = 0.2f;
bool nuke_time = false;
float nuke_cooldown = 0.0f;
float center_pulse_timer = 0.0f;
bool center_pulse = false;
float center_pulse_cd = 1.0f;
float hand_size = 1.0f;
const glm::vec3 HAND_ORIGIN = glm::vec3(0.2f, -0.25f, -0.25f);
const float BREATH_SPEED = 2.0f * glm::pi<float>() / 10.0f; // every 10 sec
const float BREATH_BOB = 0.002f;
const float BREATH_TILT = glm::radians(1.5f);

// noise gen stuff 
GLuint noise_texture;

void render_gbuffer(const glm::mat4& view_proj, const fb& gbuf);
enum class pass { main, reflection, probe_bake };
void render_lit(const glm::mat4& view_proj, const glm::mat3& view, const glm::vec3& eye_pos, const fb& gbuf,
	const fb& hdr_target, pass p, float particle_size = 0.0f);

void reload_shaders() {
	glDeleteProgram(opaque_shader);
	glDeleteProgram(transparent_shader);
	glDeleteProgram(lighting_shader);
	glDeleteProgram(sky_shader);
	glDeleteProgram(debug_shader);
	glDeleteProgram(tonemap_shader);
	glDeleteProgram(bloom_up_shader);
	glDeleteProgram(bloom_down_shader);
	glDeleteProgram(cubemap_sky_shader);
	glDeleteProgram(godrays_shader);
	glDeleteProgram(combine_shader);
	glDeleteProgram(fxaa_shader);
	glDeleteProgram(water_shader);

	opaque_shader = load_shader("opaque.vertex.glsl", "opaque.frag.glsl");
	transparent_shader = load_shader("transparent.vertex.glsl", "transparent.frag.glsl");
	lighting_shader = load_shader("fullscreen.vertex.glsl", "lighting.frag.glsl");
	sky_shader = load_shader("fullscreen.vertex.glsl", "sky.frag.glsl");
	debug_shader = load_shader("fullscreen.vertex.glsl", "debug.frag.glsl");
	tonemap_shader = load_shader("fullscreen.vertex.glsl", "tonemap.frag.glsl");
	bloom_up_shader = load_shader("fullscreen.vertex.glsl", "bloom_up.frag.glsl");
	bloom_down_shader = load_shader("fullscreen.vertex.glsl", "bloom_down.frag.glsl");
	cubemap_sky_shader = load_shader("fullscreen.vertex.glsl", "cubemap_sky.frag.glsl");
	godrays_shader = load_shader("fullscreen.vertex.glsl", "godrays.frag.glsl");
	combine_shader = load_shader("fullscreen.vertex.glsl", "combine.frag.glsl");
	fxaa_shader = load_shader("fullscreen.vertex.glsl", "fxaa.frag.glsl");
	water_shader = load_shader("transparent.vertex.glsl", "water.frag.glsl");

	reload_particle_shader();
	reload_water_sim_shader();
}


GLuint cubemap_fbo = 0;
GLuint cubemap_texture = 0;

GLuint sh_coeffs;

const vec3 CUBE_DIR[] = {
		vec3(1.0f,0.0f,0.0f),
		vec3(-1.0f,0.0f,0.0f),
		vec3(0.0f,1.0f,0.0f),
		vec3(0.0f,-1.0f,0.0f),
		vec3(0.0f,0.0f,1.0f),
		vec3(0.0f,0.0f,-1.0f),
};

const glm::vec3 CUBE_UP[] = {
	vec3(0.0f, -1.0f,  0.0f),
	vec3(0.0f, -1.0f,  0.0f),
	vec3(0.0f,  0.0f,  1.0f),
	vec3(0.0f,  0.0f, -1.0f),
	vec3(0.0f, -1.0f,  0.0f),
	vec3(0.0f, -1.0f,  0.0f),
};


void render_skybox(size_t w, size_t h) {
	//size_t tex_size = max(w, h);
	size_t tex_size = 2000;
	
	glDeleteFramebuffers(1, &cubemap_fbo);
	glDeleteTextures(1, &cubemap_texture);

	glCreateFramebuffers(1, &cubemap_fbo);
	glCreateTextures(GL_TEXTURE_CUBE_MAP, 1, &cubemap_texture);
	glTextureStorage2D(cubemap_texture, 1, GL_RGBA16F, (GLsizei)tex_size, (GLsizei)tex_size);
	glTextureParameteri(cubemap_texture, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTextureParameteri(cubemap_texture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTextureParameteri(cubemap_texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTextureParameteri(cubemap_texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTextureParameteri(cubemap_texture, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);

	glViewport(0, 0, tex_size, tex_size);

	const float TIME = 45.0f;
	
	glm::mat4 proj = glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 10.0f);

	glBindFramebuffer(GL_FRAMEBUFFER, cubemap_fbo);
	bind_shader(sky_shader);
	glUniform3fv(1, 1, glm::value_ptr(glm::vec3(0, 0, 0)));
	glUniform3fv(2, 1, glm::value_ptr(sundir));
	glUniform1f(3, TIME);
	

	glBindTextureUnit(5, noise_texture);
	for (size_t i{}; i < 6; ++i) {
		glNamedFramebufferTextureLayer(cubemap_fbo, GL_COLOR_ATTACHMENT0, cubemap_texture, 0, i);
		glClear(GL_COLOR_BUFFER_BIT);
		
		glm::mat4 view = lookAt({ 0.0f,0.0f,0.0f }, CUBE_DIR[i], CUBE_UP[i]);
		glm::mat4 ivp = glm::inverse(proj * view);

		glUniformMatrix4fv(0, 1, GL_FALSE, glm::value_ptr(ivp));

		draw_fullscreen();
		
	}
	unbind_shader();

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, (GLsizei)w, (GLsizei)h);

	glEnable(GL_DEPTH_TEST);
	glEnable(GL_CULL_FACE);
	glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
}

// shadows
const glm::vec3 SCENE_MIN = { -15.5f, -2.0f, -15.5f };
const glm::vec3 SCENE_MAX = { 15.5f, 14.0f,  15.5f };

glm::mat4 compute_light_view_proj() {
	glm::vec3 center = 0.5f * (SCENE_MIN + SCENE_MAX);
	glm::vec3 dir = glm::normalize(sundir);
	glm::vec3 up = std::abs(dir.y) > 0.99f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0); // no up = dir 
	glm::mat4 light_view = glm::lookAt(center - dir, center, up);
	glm::vec3 lmin(FLT_MAX);
	glm::vec3 lmax(-FLT_MAX);
	for (int i = 0; i < 8; ++i) {
		// this might be the most awesome way to permute anything i cant lie
		glm::vec3 corner = {
			(i & 1) ? SCENE_MAX.x : SCENE_MIN.x,
			(i & 2) ? SCENE_MAX.y : SCENE_MIN.y,
			(i & 4) ? SCENE_MAX.z : SCENE_MIN.z,
		}; 
		glm::vec3 c = glm::vec3(light_view * glm::vec4(corner, 1.0f));
		lmin = glm::min(lmin, c);
		lmax = glm::max(lmax, c);
	}
	glm::mat4 light_proj = glm::ortho(lmin.x, lmax.x, lmin.y, lmax.y, -lmax.z, -lmin.z);
	return light_proj * light_view;
}

GLuint shadow_texture = 0;
glm::mat4 light_vp = {};

void build_shadow_map() {
	const int SHADOW_SIZE = 4096;

	light_vp = compute_light_view_proj();

	glDeleteTextures(1, &shadow_texture);
	glCreateTextures(GL_TEXTURE_2D, 1, &shadow_texture);
	glTextureStorage2D(shadow_texture, 1, GL_DEPTH_COMPONENT32F, SHADOW_SIZE, SHADOW_SIZE);
	glTextureParameteri(shadow_texture, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTextureParameteri(shadow_texture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTextureParameteri(shadow_texture, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE); // returns 1 or 0 in the sampler
	glTextureParameteri(shadow_texture, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL); // based on this function ^
	glTextureParameteri(shadow_texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
	glTextureParameteri(shadow_texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
	float border[] = { 1.0f, 1.0f, 1.0f, 1.0f };
	glTextureParameterfv(shadow_texture, GL_TEXTURE_BORDER_COLOR, border); // so that the border is lit (shouldnt happen if bounds are good tho btw)
	
	GLuint shadow_fbo;
	glCreateFramebuffers(1, &shadow_fbo);
	glNamedFramebufferDrawBuffer(shadow_fbo, GL_NONE);
	glNamedFramebufferReadBuffer(shadow_fbo, GL_NONE);
	glNamedFramebufferTexture(shadow_fbo, GL_DEPTH_ATTACHMENT, shadow_texture, 0);

	GLuint shadow_shader = load_shader("opaque.vertex.glsl", "shadow.frag.glsl");
	glBindFramebuffer(GL_FRAMEBUFFER, shadow_fbo);
	glViewport(0, 0, SHADOW_SIZE, SHADOW_SIZE);
	glClear(GL_DEPTH_BUFFER_BIT);
	glEnable(GL_DEPTH_TEST);
	// preventing shadow acne
	glEnable(GL_POLYGON_OFFSET_FILL); 
	glPolygonOffset(2.0f, 4.0f); // bias
	bind_shader(shadow_shader);
	glUniformMatrix4fv(0, 1, GL_FALSE, glm::value_ptr(light_vp));
	draw_opaque();
	unbind_shader();
	glDisable(GL_POLYGON_OFFSET_FILL);
	glDeleteFramebuffers(1, &shadow_fbo);
	glDeleteProgram(shadow_shader);
}

// probes
struct probe {
	glm::vec4 capture_influence; // capture positon + influence radius (weight)
	glm::vec4 proxy; // real center
};

std::vector<probe> probes;
GLuint probe_cubes = 0; // cube map array
GLuint probe_ssbo = 0; // ssbo of probes

void upload_probes() {
	const size_t PROBE_SIZE = 256;
	const size_t PROBE_LEVELS = 1 + (size_t)std::floor(std::log2(PROBE_SIZE)); // this will give 9 because 2^8 is 256, thus set mip levels to 8 in shader

	if (probes.empty()) return;

	glDeleteBuffers(1, &probe_ssbo);
	glCreateBuffers(1, &probe_ssbo);
	glNamedBufferStorage(probe_ssbo, probes.size() * sizeof(probe), probes.data(), BufferStorageMask::GL_NONE_BIT);

	// baking
	glDeleteTextures(1, &probe_cubes);
	glCreateTextures(GL_TEXTURE_CUBE_MAP_ARRAY, 1, &probe_cubes);
	glTextureStorage3D(probe_cubes, PROBE_LEVELS, GL_RGBA16F, PROBE_SIZE, PROBE_SIZE, (GLsizei)(6 * probes.size()));
	glTextureParameteri(probe_cubes, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTextureParameteri(probe_cubes, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTextureParameteri(probe_cubes, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTextureParameteri(probe_cubes, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTextureParameteri(probe_cubes, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

	fb pgbuf = create_fb(PROBE_SIZE, PROBE_SIZE, { GL_SRGB8_ALPHA8, GL_RGBA16F, GL_R11F_G11F_B10F }); // same as actual gbuffer
	fb phdr;
	phdr.width = PROBE_SIZE;
	phdr.height = PROBE_SIZE;
	glCreateFramebuffers(1, &phdr.fbo); // hdr texture
	glNamedFramebufferTexture(phdr.fbo, GL_DEPTH_STENCIL_ATTACHMENT, pgbuf.depth, 0);
	glm::mat4 proj = glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 1000.0f);
	set_visible(4, false); // no hand

	for (size_t p{}; p < probes.size(); ++p) {
		const glm::vec3& pos = glm::vec3(probes[p].capture_influence);
		for (size_t i{}; i < 6; ++i) {
			glNamedFramebufferTextureLayer(phdr.fbo, GL_COLOR_ATTACHMENT0, probe_cubes, 0, (GLint)(6 * p + i));
			glm::mat4 v = glm::lookAt(pos, pos + CUBE_DIR[i], CUBE_UP[i]);
			glm::mat4 vp = proj * v;
			render_gbuffer(vp, pgbuf);
			render_lit(vp, glm::mat3(v), pos, pgbuf, phdr, pass::probe_bake); // static sky
		}
	}
	glGenerateTextureMipmap(probe_cubes);
	
	destroy_fb(pgbuf);
	glDeleteFramebuffers(1, &phdr.fbo);
}

// water
fb refl_gbuffer;
fb refl_hdr;
const float WATER_Y = -0.65f;

void init_water(size_t w, size_t h) {
	refl_gbuffer = create_fb(w / 2, h / 2, { GL_SRGB8_ALPHA8, GL_RGBA16F, GL_R11F_G11F_B10F });
	refl_hdr = create_fb(w / 2, h / 2, { GL_RGBA16F }, false, GL_LINEAR);
	glNamedFramebufferTexture(refl_hdr.fbo, GL_DEPTH_STENCIL_ATTACHMENT, refl_gbuffer.depth, 0);
}

void resize_water(size_t w, size_t h) {
	resize_fb(refl_gbuffer, w / 2, h / 2);
	resize_fb(refl_hdr, w / 2, h / 2);
	glNamedFramebufferTexture(refl_hdr.fbo, GL_DEPTH_STENCIL_ATTACHMENT, refl_gbuffer.depth, 0);
}

void destroy_water() {
	destroy_fb(refl_gbuffer);
	destroy_fb(refl_hdr);
}

// end of water

void load_scene() {
	const std::string M = "../models/";
	const std::string T = "../textures/";

	const textures_list stone_quartzite_bowl = {
		.albedo = T + "Poliigon_StoneQuartzite_8060_BaseColor.jpg",
		.ambient_occlusion = T + "Poliigon_StoneQuartzite_8060_AmbientOcclusion.jpg",
		.normal = T + "bowl_normals.png",
		.roughness = T + "Poliigon_StoneQuartzite_8060_Roughness.jpg",
	};
	
	const textures_list stone_quartzite_interior = {
		.albedo = T + "Poliigon_StoneQuartzite_8060_BaseColor.jpg",
		.ambient_occlusion = T + "ao_baked_interior.png",
		.normal = T + "Poliigon_StoneQuartzite_8060_Normal.png",
		.roughness = T + "Poliigon_StoneQuartzite_8060_Roughness.jpg",
	};

	const textures_list mud_with_vegetation = {
		.albedo = T + "mud_with_vegetation_albedo.png",
		.ambient_occlusion = T + "mud_with_vegetation_ao.png",
		.normal = T + "mud_with_vegetation_Normal-ogl.png",
		.roughness = T + "mud_with_vegetation_Roughness.png",
	};

	const textures_list tree_mushroom = {
		.albedo = T + "tree_mushroom_BaseColor.png",
		.ambient_occlusion = T + "tree_mushroom_AO.png",
		.normal = T + "tree_mushroom_Normal.png",
		.emissive = T + "tree_mushroom_Emissive.png",
		.roughness = T + "tree_mushroom_Roughness.png",
	};

	const textures_list steve = {
		.albedo = T + "steve.png"
	};

	load_opaque((M + "interior.ply").c_str(), stone_quartzite_interior);
	load_opaque((M + "bowl.ply").c_str(), stone_quartzite_bowl);
	load_opaque((M + "mud.ply").c_str(), mud_with_vegetation);
	load_opaque((M + "mushroom.ply").c_str(), tree_mushroom);
	load_opaque((M + "hand.ply").c_str(), steve);
	load_water((M + "floor.ply").c_str());

	load_transparent((M + "windows.ply").c_str());
	// sun / moon: directional, position and radius are ignored
	add_light(light_type::directional, { 0, 0, 0 }, { 0.92f, 0.92f, 1.00f }, 1.0f, 0.0f, sundir);

	// ring of 6 coloured point lights floating above the walkway (radius 10, height 3)
	add_light(light_type::point, { 10.0f, 3.0f,  0.00f }, { 1.0f, 0.4f, 0.2f }, 3.0f, 8.0f);
	add_light(light_type::point, { 5.0f, 3.0f,  8.66f }, { 0.2f, 0.6f, 1.0f }, 3.0f, 8.0f);
	add_light(light_type::point, { -5.0f, 3.0f,  8.66f }, { 0.3f, 1.0f, 0.4f }, 3.0f, 8.0f);
	add_light(light_type::point, { -10.0f, 3.0f,  0.00f }, { 1.0f, 0.2f, 0.8f }, 3.0f, 8.0f);
	add_light(light_type::point, { -5.0f, 3.0f, -8.66f }, { 1.0f, 0.9f, 0.3f }, 3.0f, 8.0f);
	add_light(light_type::point, { 5.0f, 3.0f, -8.66f }, { 0.6f, 0.3f, 1.0f }, 3.0f, 8.0f);

	//// big spotlight high above the centre, pointing straight down
	//add_light(light_type::spot, { 0.0f, 12.0f, 0.0f }, { 1.0f, 1.0f, 1.0f }, 5.0f, 25.0f,
	//	{ 0.0f, -1.0f, 0.0f }, 25.0f, 40.0f);

	// probes (generated)
	// shared proxy: a sphere fitted to the cylindrical room (centre on the axis, radius ~ wall radius)
	const glm::vec4 ROOM_PROXY = { 0.0f, 4.0f, 0.0f, 16.0f };

	// ring 1: room-wide, r = 7.5, y = 3, influence 15
	probes.push_back({ {  0.00f, 3.0f,  7.50f, 15.0f }, ROOM_PROXY });   //  90 deg
	probes.push_back({ { -6.50f, 3.0f, -3.75f, 15.0f }, ROOM_PROXY });   // 210 deg
	probes.push_back({ {  6.50f, 3.0f, -3.75f, 15.0f }, ROOM_PROXY });   // 330 deg

	// ring 2: under the canopy, around the trunk, r = 4, y = 5, influence 7
	probes.push_back({ {  3.46f, 5.0f,  2.00f, 7.0f }, ROOM_PROXY });    //  30 deg
	probes.push_back({ { -3.46f, 5.0f,  2.00f, 7.0f }, ROOM_PROXY });    // 150 deg
	probes.push_back({ {  0.00f, 5.0f, -4.00f, 7.0f }, ROOM_PROXY });    // 270 deg

	// ring 3: beside the canopy, r = 9, y = 9.5, influence 9
	probes.push_back({ {  7.79f, 9.5f,  4.50f, 9.0f }, ROOM_PROXY });    //  30 deg
	probes.push_back({ { -7.79f, 9.5f,  4.50f, 9.0f }, ROOM_PROXY });    // 150 deg
	probes.push_back({ {  0.00f, 9.5f, -9.00f, 9.0f }, ROOM_PROXY });    // 270 deg

	upload();
	set_water_model_matrix(glm::translate(glm::mat4(1.0f), glm::vec3(0, WATER_Y, 0)));
}

GLuint depth_copy = 0;
void create_depth_copy(size_t w, size_t h) {
	glDeleteTextures(1, &depth_copy);
	glCreateTextures(GL_TEXTURE_2D, 1, &depth_copy);
	glTextureStorage2D(depth_copy, 1, GL_DEPTH32F_STENCIL8, (GLsizei)w, (GLsizei)h); // same format as gbuffer depth
	glTextureParameteri(depth_copy, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_NEAREST));
	glTextureParameteri(depth_copy, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_NEAREST));
}

struct App : public OpenGLApplication
{
	App()
		: cameraPush_(0.f, 0.f, 0.f),
		cameraOrientation_(0.f, 0.f)
    , currentScene_(0)
    , isMouseMotionEnabled_(false)
    {
    }
	
	void init() override
	{
		setKeybindMessage(
			"ESC : quit the application." "\n"
			"W : move forward." "\n"
			"S : move backward." "\n"
			"A : move left." "\n"
			"D : move right." "\n"
			"Q : move down." "\n"
			"E / Space : move up / jump." "\n"
			"Arrows : rotate the camera." "\n"
			"Mouse : rotate the camera." "\n"
			"V : toggle mouse capture." "\n"
			"H : hide ImGui." "\n"
			"T : toggle fullscreen." "\n"
			"R : drop the NUKE (big splash in the water at your position)." "\n"
		);

		load_scene();
		reload_shaders();
		reset_positions();
		create_fullscreen();
		glEnable(GL_FRAMEBUFFER_SRGB);

		// generate noise
		glCreateTextures(GL_TEXTURE_3D, 1, &noise_texture);
		glTextureStorage3D(noise_texture, 1, GL_R8, 128, 128, 128);
		glTextureParameteri(noise_texture, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_LINEAR));
		glTextureParameteri(noise_texture, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_LINEAR));
		glTextureParameteri(noise_texture, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_REPEAT));
		glTextureParameteri(noise_texture, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_REPEAT));
		glTextureParameteri(noise_texture, GL_TEXTURE_WRAP_R, static_cast<GLint>(GL_REPEAT));

		GLuint gen = load_compute_shader("noise.comp.glsl");
		bind_shader(gen);
		glBindImageTexture(0, noise_texture, 0, GL_TRUE, 0, GL_WRITE_ONLY, GL_R8); // write to all layers of 
		glDispatchCompute(128 / 8, 128 / 8, 128 / 8);
		glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT);
		unbind_shader();
		glDeleteProgram(gen);

		size_t w = window_.getSize().x; 
		size_t h = window_.getSize().y;
		particle_size = 0.5f * h;
		gbuffer = create_fb(w, h, { GL_SRGB8_ALPHA8, GL_RGBA16F, GL_R11F_G11F_B10F });
		// DIFFUSE RGB + AO A
		// NORMALS RGB + ROUGHNESS A
		// EMISSIVE RGB
		// DEPTH + STENCIL IN DEPTH
		create_depth_copy(w, h);
		hdr = create_fb(w, h, { GL_RGBA16F }, false, GL_LINEAR);
		render_skybox(w,h);

		ldr = create_fb(w, h, { GL_SRGB8_ALPHA8 }, false, GL_LINEAR);

		// godrays
		godrays = create_fb(w, h, {GL_RGBA16F}, false, GL_LINEAR);

		init_water(w,h);
		create_water_sim();

		// sample sh coeffs
		glCreateBuffers(1, &sh_coeffs);
		glNamedBufferStorage(sh_coeffs, 9 * sizeof(glm::vec4), nullptr, BufferStorageMask::GL_NONE_BIT);

		GLuint shader = load_compute_shader("sh.comp.glsl");
		bind_shader(shader);
		glBindTextureUnit(0, cubemap_texture);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, sh_coeffs);
		glDispatchCompute(1, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		unbind_shader();
		glDeleteProgram(shader);

		glNamedFramebufferTexture(hdr.fbo, GL_DEPTH_STENCIL_ATTACHMENT, gbuffer.depth, 0);
		
		for (int i = 0; i < BLOOM_LEVELS; ++i) {
			w = std::max<size_t>(1, w / 2);
			h = std::max<size_t>(1, h / 2);
			bloom.push_back(create_fb(w, h, { GL_RGBA16F }, false, GL_LINEAR));
		}

		lights_ssbo = upload_lights();

		set_visible(4, false);
		build_shadow_map();

		upload_probes();
		glEnable(GL_CULL_FACE);

		create_particles();
    }

	void drawFrame() override
	{
		if (show_ui) {
			ImGui::Begin("Scene Parameters");
			ImGui::Text("%.0f fps (%.2f ms)", ImGui::GetIO().Framerate, 1000.0f / ImGui::GetIO().Framerate);
			ImGui::Checkbox("STATIC SKY (IF LAGGING ENABLE)", &static_sky);
			glm::vec3 p = get_eye_position();
			ImGui::Text("Camera: %.2f, %.2f, %.2f", p.x, p.y, p.z);
			if (ImGui::Button("Copy position")) {
				char buf[64];
				snprintf(buf, sizeof(buf), "{ %.2ff, %.2ff, %.2ff }", p.x, p.y, p.z);
				ImGui::SetClipboardText(buf);
			}
			if (ImGui::Button("Reload Shaders")) reload_shaders();
			ImGui::SliderFloat("FOV", &fov, 50.0f, 100.0f, "%.0f deg");
			ImGui::SliderInt("Particle count", &particle_count, 0, 2000, "%d");
			ImGui::Checkbox("10M particles", &mad_particles);
			ImGui::Checkbox("No clip", &noclip);
			ImGui::Checkbox("Debug view", &debug);
			const char* views[] = { "Albedo", "AO", "Normal", "Roughness", "Emissive", "Depth" };
			ImGui::Combo("G-buffer view", &dbg_mode, views, IM_ARRAYSIZE(views));
			const char* tonemapper[] = { "Reinhard", "AECS", "Hable", "None" };
			ImGui::Combo("Tonemapper", &tmp_mode, tonemapper, IM_ARRAYSIZE(tonemapper));
			ImGui::SliderFloat("Exposure", &exposure, 0.1f, 5.0f, "%.1f");
			ImGui::SliderFloat("Hand Size", &hand_size, 1.0f, 2.0f, "%.1f");
			ImGui::SliderFloat("Temperature", &temperature, -1.0f, 1.0f, "%.1f");
			ImGui::SliderFloat("Bloom radius", &bloom_radius, 0.0f, 0.02f, "%.4f");
			ImGui::SliderFloat("Bloom strength", &bloom_strength, 0.0f, 0.2f, "%.3f");
			ImGui::Checkbox("Render godrays", &render_godrays);
			ImGui::Checkbox("FXAA", &fxaa);
			ImGui::SliderFloat("Nuke radius", &nuke_radius, 0.5f, 3.0f, "%.1f");
			ImGui::SliderFloat("Nuke strength", &nuke_strength, 0.1f, 0.5f, "%.2f");
			ImGui::Checkbox("Center pulse", &center_pulse);
			ImGui::SliderFloat("Center pulse cooldown", &center_pulse_cd, 0.1f, 3.0f, "%.1f s");
			ImGui::End();
		}
        
        
		sceneMain();
	}

	void onClose() override
	{
		glDeleteProgram(opaque_shader);
		glDeleteProgram(transparent_shader);
		glDeleteProgram(lighting_shader);
		glDeleteProgram(sky_shader);
		glDeleteProgram(tonemap_shader);
		glDeleteProgram(debug_shader);
		glDeleteProgram(bloom_up_shader);
		glDeleteProgram(bloom_down_shader);
		glDeleteProgram(cubemap_sky_shader);
		glDeleteProgram(combine_shader);
		glDeleteTextures(1, &cubemap_texture);
		glDeleteFramebuffers(1, &cubemap_fbo);
		glDeleteTextures(1, &depth_copy);
		destroy_fb(gbuffer);
		destroy_fb(hdr);
		destroy_fb(godrays);
		glDeleteProgram(godrays_shader);
		glDeleteBuffers(1, &lights_ssbo);
		glDeleteBuffers(1, &sh_coeffs);
		destroy_water();
		cleanup();
		for (auto& b : bloom) destroy_fb(b);
		bloom.clear();
		glDeleteTextures(1, &noise_texture);
		glDeleteBuffers(1, &probe_ssbo);
		glDeleteTextures(1, &probe_cubes);
		glDeleteTextures(1, &shadow_texture);
		glDeleteProgram(fxaa_shader);
		destroy_fb(ldr);
		destroy_particles();
		destroy_water_sim();
	}

	void onKeyPress(const sf::Event::KeyPressed& key) override
	{
		using enum sf::Keyboard::Key;
		switch (key.code)
		{
		    case Escape:
		        window_.close();
	        break;
		    case V:
		        isMouseMotionEnabled_ = !isMouseMotionEnabled_;
		        if (isMouseMotionEnabled_)
		        {
		            window_.setMouseCursorGrabbed(true);
		            window_.setMouseCursorVisible(false);
	            }
	            else
	            {
	                window_.setMouseCursorGrabbed(false);
	                window_.setMouseCursorVisible(true);
                }
	        break;
			case H:
				show_ui = !show_ui;
			break;
			case T:
				toggle_fullscreen(window_);
			break;
			case R:
				if (nuke_cooldown >= 2.0f) {
					nuke_time = true;
					nuke_cooldown = 0.0f;
				}
			break;
		    default: break;
		}
	}

	void onResize(const sf::Event::Resized& event) override
	{
		if (event.size.x == 0 || event.size.y == 0)
			return;
		size_t w = window_.getSize().x;
		size_t h = window_.getSize().y;
		particle_size = 0.5f * h;
		create_depth_copy(w, h);
		resize_fb(gbuffer, w, h);
		resize_fb(hdr, w, h);
		resize_water(w, h);
		glNamedFramebufferTexture(hdr.fbo, GL_DEPTH_STENCIL_ATTACHMENT, gbuffer.depth, 0);
		//render_skybox(w, h);
		resize_fb(godrays, w, h);
		resize_fb(ldr, w, h);
		resize_water(w, h);
		for (auto& b : bloom) destroy_fb(b);
		bloom.clear();
		for (int i = 0; i < BLOOM_LEVELS; ++i) {
			w = std::max<size_t>(1, w / 2);
			h = std::max<size_t>(1, h / 2);
			bloom.push_back(create_fb(w, h, { GL_RGBA16F }, false, GL_LINEAR));
		}
	}
	
	void updateCameraInput() 
    {
        if (!window_.hasFocus())
            return;
            
        if (isMouseMotionEnabled_)
        {
            sf::Vector2u windowSize = window_.getSize();
            sf::Vector2i windowHalfSize(windowSize.x / 2.0f, windowSize.y / 2.0f);
            sf::Mouse::setPosition(windowHalfSize, window_);
        }
        
        float cameraMouvementX = 0;
        float cameraMouvementY = 0;
        
        const float KEYBOARD_MOUSE_SENSITIVITY = 1.5f;
        
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up))
            cameraMouvementX -= KEYBOARD_MOUSE_SENSITIVITY;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down))
            cameraMouvementX += KEYBOARD_MOUSE_SENSITIVITY;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left))
            cameraMouvementY -= KEYBOARD_MOUSE_SENSITIVITY;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right))
            cameraMouvementY += KEYBOARD_MOUSE_SENSITIVITY;
        
        cameraOrientation_.y -= cameraMouvementY * deltaTime_;
        cameraOrientation_.x -= cameraMouvementX * deltaTime_;

        // Keyboard input
        cameraPush_ = glm::vec3(0.0);
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W))
			cameraPush_.z -= 1;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S))
			cameraPush_.z += 1;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A))
			cameraPush_.x -= 1;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D))
			cameraPush_.x += 1;
            
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Q))
			cameraPush_.y -= 1;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::E) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Space))
			cameraPush_.y += 1;

		cameraPush_ = glm::rotate(glm::mat4(1.0f), cameraOrientation_.y, glm::vec3(0.0, 1.0, 0.0)) * glm::vec4(cameraPush_, 1);
    }
    
	void onEvent(const sf::Event& event) override
	{
		if (!isMouseMotionEnabled_)
			return;

		if (const auto* raw = event.getIf<sf::Event::MouseMovedRaw>()) {
			const float SENSITIVITY = 0.002f;
			cameraOrientation_.y -= raw->delta.x * SENSITIVITY;
			cameraOrientation_.x -= raw->delta.y * SENSITIVITY;
		}
	}

    void sceneMain()
    {
		updateCameraInput();
		
		sf::Vector2u size = window_.getSize();
		float aspect = size.y > 0 ? float(size.x) / float(size.y) : 1.0f;
		glm::mat4 proj = glm::perspective(glm::radians(fov), aspect, 0.1f, 1000.0f);
		glm::mat4 view = get_view(cameraPush_, cameraOrientation_, noclip, deltaTime_);
		glm::mat4 view_proj = glm::perspective(glm::radians(fov), aspect, 0.1f, 1000.0f) * view;
		glm::mat4 inv_view_proj = glm::inverse(view_proj);

		glm::vec3 eye_pos = get_eye_position();
		current_time += deltaTime_;
		nuke_cooldown += deltaTime_;
		if (nuke_time) {
			nuke_time = false;
			add_water_poke(eye_pos.xz, nuke_radius, nuke_strength);
		}
		if (center_pulse) {
			center_pulse_timer += deltaTime_;
			if (center_pulse_timer >= center_pulse_cd) {
				center_pulse_timer -= center_pulse_cd;
				add_water_poke(glm::vec2(0.0f, 0.0f), 7.5f, 0.5f);
			}
		}

		update_water_sim((float)deltaTime_);

		// hands
		if (noclip) {
			set_visible(4, false);
		}
		else {
			set_visible(4, true);
			float fov_push = 0.2f * ((fov - 50.0f) / 50.0f);
			glm::mat4 camera_world = glm::translate(glm::mat4(1.0f), eye_pos)
				* glm::rotate(glm::mat4(1.0f), cameraOrientation_.y, glm::vec3(0, 1, 0))
				* glm::rotate(glm::mat4(1.0f), cameraOrientation_.x, glm::vec3(1, 0, 0));
			glm::mat4 to_origin = glm::translate(glm::mat4(1.0f), -HAND_ORIGIN);
			glm::mat4 from_origin = glm::translate(glm::mat4(1.0f), HAND_ORIGIN);
			float t = (float)current_time;
			float b = sin(t * BREATH_SPEED);
			glm::mat4 local =
				glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, b * BREATH_BOB, 0.0f))
				* glm::rotate(glm::mat4(1.0f), sin(t * BREATH_SPEED - 0.6f) * BREATH_TILT, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(hand_size));
			glm::mat4 hand_trans = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, fov_push));
			glm::mat4 hand = camera_world * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, fov_push)) * from_origin * local * to_origin;
			set_model_matrix(4, hand);
		}

		render_gbuffer(view_proj, gbuffer);

		if (debug) {
			bind_default_fb(window_.getSize().x, window_.getSize().y);
			glDisable(GL_DEPTH_TEST);

			bind_shader(debug_shader);
			glBindTextureUnit(0, gbuffer.colors[0]);
			glBindTextureUnit(1, gbuffer.colors[1]);
			glBindTextureUnit(2, gbuffer.colors[2]);
			glBindTextureUnit(3, gbuffer.depth);
			glUniform1i(0, dbg_mode);
			glUniform1f(1, 0.1f);
			glUniform1f(2, 1000.0f);
			draw_fullscreen();
			unbind_shader();
			return;
		}
		glm::mat4 mirror(1.0f);
		mirror[1][1] = -1.0f;
		mirror[3][1] = 2.0f * WATER_Y;
		glm::mat4 refl_vp = view_proj * mirror;
		glm::vec3 refl_eye = { eye_pos.x, 2.0f * WATER_Y - eye_pos.y, eye_pos.z };
		glEnable(GL_CLIP_DISTANCE0);
		glFrontFace(GL_CW);
		set_visible(4, false);
		render_gbuffer(refl_vp, refl_gbuffer);
		glFrontFace(GL_CCW);
		glDisable(GL_CLIP_DISTANCE0);
		render_lit(refl_vp, glm::mat3(1.0f), refl_eye, refl_gbuffer, refl_hdr, pass::reflection, proj[1][1] * 0.5f * refl_hdr.height);

		render_lit(view_proj, view, eye_pos, gbuffer, hdr, pass::main, proj[1][1] * particle_size);

		glm::vec4 clip = view_proj * glm::vec4(-sundir, 0.0f);
		// screenspace godrays
		if (render_godrays && clip.w > 0.0f) { // sun is in front
			glm::vec2 sun_uv = glm::vec2(clip) / clip.w * 0.5f + 0.5f; // sun to NDC to UV
			bind_framebuffer(godrays);
			glDisable(GL_DEPTH_TEST);
			bind_shader(godrays_shader);
			glBindTextureUnit(0, hdr.colors[0]);
			glBindTextureUnit(1, gbuffer.depth);
			glUniform2fv(0, 1, glm::value_ptr(sun_uv));
			draw_fullscreen();
			unbind_shader();
			glEnable(GL_BLEND);
			glBlendFunc(GL_ONE, GL_ONE);
			bind_framebuffer(hdr);
			bind_shader(combine_shader);
			glBindTextureUnit(0, godrays.colors[0]);
			draw_fullscreen();
			unbind_shader();
			glEnable(GL_DEPTH_TEST);
			glDisable(GL_BLEND);
		}

		// bloom 
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_BLEND);
		glUseProgram(bloom_down_shader);
		for (size_t i = 0; i < bloom.size(); ++i) {
			const fb& src = (i == 0) ? hdr : bloom[i - 1];
			bind_framebuffer(bloom[i]);
			glBindTextureUnit(0, src.colors[0]);
			glUniform2f(0, 1.0f / src.width, 1.0f / src.height);
			draw_fullscreen();
		}
		glEnable(GL_BLEND);
		glBlendFunc(GL_ONE, GL_ONE);
		glUseProgram(bloom_up_shader);
		glUniform1f(0, bloom_radius);
		for (size_t i = bloom.size() - 1; i > 0; --i) {
			bind_framebuffer(bloom[i - 1]);
			glBindTextureUnit(0, bloom[i].colors[0]);
			draw_fullscreen();
		}
		glDisable(GL_BLEND);

		// tonemapper
		if (fxaa) {
			bind_framebuffer(ldr);
		}
		else {
			bind_default_fb(window_.getSize().x, window_.getSize().y);
		}
		glDisable(GL_DEPTH_TEST);
		bind_shader(tonemap_shader);
		glBindTextureUnit(0, hdr.colors[0]);
		glBindTextureUnit(1, bloom[0].colors[0]);
		glUniform1i(0, tmp_mode);
		glUniform1f(1, exposure);
		glUniform1f(2, temperature);
		glUniform1f(3, bloom_strength);
		draw_fullscreen();
		unbind_shader();
		glEnable(GL_DEPTH_TEST);
		glDepthMask(GL_TRUE);
		
		// fxaa
		if (fxaa) {
			bind_default_fb(window_.getSize().x, window_.getSize().y);
			glDisable(GL_DEPTH_TEST);
			bind_shader(fxaa_shader);
			glBindTextureUnit(0, ldr.colors[0]);
			draw_fullscreen();
			unbind_shader();
			glEnable(GL_DEPTH_TEST);
			glDepthMask(GL_TRUE);
		}
    }
    
private:    
	glm::vec3 cameraPush_;
    glm::vec2 cameraOrientation_;
    
    // Imgui var
    const char* const SCENE_NAMES[1] = {
        "Main Scene"
    };
    const int N_SCENE_NAMES = sizeof(SCENE_NAMES) / sizeof(SCENE_NAMES[0]);
    int currentScene_;
    
    bool isMouseMotionEnabled_;
};


void render_gbuffer(const glm::mat4& view_proj, const fb& gbuf) {
	bind_framebuffer(gbuf);
	glClearColor(0, 0, 0, 0);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
	glEnable(GL_DEPTH_TEST);

	bind_shader(opaque_shader);
	glUniformMatrix4fv(0, 1, GL_FALSE, glm::value_ptr(view_proj));

	draw_opaque();

	unbind_shader();
}

void render_lit(const glm::mat4& view_proj, const glm::mat3& view, const glm::vec3& eye_pos, const fb& gbuf, const fb& hdr_target, pass p, float particle_size) {
	glm::mat4 inv_view_proj = glm::inverse(view_proj);
	
	const bool use_probe = p != pass::probe_bake;
	const bool static_sky_pass = p == pass::probe_bake || static_sky;
	
	// sky
	bind_framebuffer(hdr_target);
	if (static_sky_pass) {
		glDisable(GL_DEPTH_TEST);
		glBindTextureUnit(0, cubemap_texture);
		bind_shader(cubemap_sky_shader);
		glUniformMatrix4fv(0, 1, GL_FALSE, glm::value_ptr(inv_view_proj));
		glUniform3fv(1, 1, glm::value_ptr(eye_pos));
		draw_fullscreen();
		unbind_shader();
		glEnable(GL_DEPTH_TEST);
	}
	else {
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glDepthMask(GL_FALSE);
		bind_shader(sky_shader);
		glUniformMatrix4fv(0, 1, GL_FALSE, glm::value_ptr(inv_view_proj));
		glUniform3fv(1, 1, glm::value_ptr(eye_pos));
		glUniform3fv(2, 1, glm::value_ptr(sundir));
		glUniform1f(3, (float)current_time);
		glBindTextureUnit(5, noise_texture);
		draw_fullscreen();
		unbind_shader();
		glDepthFunc(GL_LESS);
		glEnable(GL_DEPTH_TEST);
		glDepthMask(GL_TRUE);
	}
	// lighting
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	bind_shader(lighting_shader);
	glUniformMatrix4fv(0, 1, GL_FALSE, glm::value_ptr(inv_view_proj));
	glUniform3fv(1, 1, glm::value_ptr(eye_pos));
	glUniform1i(2, use_probe ? 1 : 0);
	glUniformMatrix4fv(3, 1, GL_FALSE, glm::value_ptr(light_vp));
	glBindTextureUnit(0, gbuf.colors[0]);
	glBindTextureUnit(1, gbuf.colors[1]);
	glBindTextureUnit(2, gbuf.colors[2]);
	glBindTextureUnit(3, gbuf.depth);
	glBindTextureUnit(4, use_probe ? probe_cubes : 0);
	glBindTextureUnit(5, cubemap_texture);
	glBindTextureUnit(6, shadow_texture);
	glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, sh_coeffs);
	glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, lights_ssbo);
	glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, use_probe ? probe_ssbo : 0);
	draw_fullscreen();
	unbind_shader();
	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	// water
	if (p != pass::reflection) {
		glEnable(GL_DEPTH_TEST);
		glDepthMask(GL_TRUE);
		glDisable(GL_CULL_FACE);
		bind_shader(water_shader);
		glUniformMatrix4fv(0, 1, GL_FALSE, glm::value_ptr(view_proj));
		glUniform3fv(1, 1, glm::value_ptr(eye_pos));
		glUniform2f(2, (float)hdr_target.width, (float)hdr_target.height);
		glUniform1i(3, use_probe ? 1 : 0);
		glUniformMatrix4fv(4, 1, GL_FALSE, glm::value_ptr(light_vp));
		glUniform3fv(5, 1, glm::value_ptr(sundir));
		glUniformMatrix3fv(6, 1, GL_FALSE, glm::value_ptr(view));
		if (p == pass::probe_bake) {
			glBindTextureUnit(1, cubemap_texture);
		}
		else {
			glBindTextureUnit(0, refl_hdr.colors[0]);
		}
		glBindTextureUnit(2, shadow_texture);
		glBindTextureUnit(3, water_sim_texture());
		glBindTextureUnit(4, use_probe ? probe_cubes : 0);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, sh_coeffs);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, lights_ssbo);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, use_probe ? probe_ssbo : 0);
		draw_water();
		glDisable(GL_BLEND);
		unbind_shader();
		glEnable(GL_CULL_FACE);
	}
	// windows
	glCopyImageSubData(gbuf.depth, GL_TEXTURE_2D, 0, 0, 0, 0,
		depth_copy, GL_TEXTURE_2D, 0, 0, 0, 0,
		(GLsizei)gbuf.width, (GLsizei)gbuf.height, 1);
	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE); // no write to depth
	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE);
	bind_shader(transparent_shader);
	glUniformMatrix4fv(0, 1, GL_FALSE, glm::value_ptr(view_proj));
	glUniform3fv(1, 1, glm::value_ptr(eye_pos));
	glUniform1f(2, (float)current_time);
	glBindTextureUnit(0, depth_copy);
	draw_transparent();
	unbind_shader();
	glEnable(GL_CULL_FACE);

	// particles (disabled if probes are disabled)
	if (p != pass::probe_bake) {
		if (p == pass::reflection) glEnable(GL_CLIP_DISTANCE0);
		draw_particles(mad_particles ? 10000000 : particle_count, view_proj, current_time, particle_size);
		glDisable(GL_CLIP_DISTANCE0);
	}
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
}

int main(int argc, char* argv[])
{
	WindowSettings settings = {};
	settings.fps = 0; // uncapped FPS
	settings.context.depthBits = 24;
	settings.context.stencilBits = 8;
	//settings.context.antiAliasingLevel = 4; FXAA switch I did not modify the base code given (but I 100% would in a heartbeat if I were to go from scratch)
	settings.context.majorVersion = 3;
	settings.context.minorVersion = 3;
	settings.context.attributeFlags = sf::ContextSettings::Attribute::Core;

	App app;
	app.run(argc, argv, "Tp4", settings);
}
