#include "object.h"
#include <vector>
#include <happly.h>
#include <unordered_map>
#include <cassert>
#include <glm/glm.hpp>
#include <cmath>
#include <glbinding/gl/gl.h>
#include <stdexcept>
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include <bit>

constexpr int TEX_SIZE = 2048;
constexpr int MIP_LEVELS = std::bit_width((unsigned)TEX_SIZE);

using namespace gl;

struct opaque_model_data {
	size_t vertex_start;
	size_t vertex_end;
	size_t index_start;
	size_t index_count;
	textures_list textures;
};

struct transparent_model_data {
	size_t vertex_start;
	size_t vertex_end;
	size_t index_start;
	size_t index_count;
};

struct vertex {
	glm::vec3 position;
	glm::vec3 normal;
	glm::vec2 uv;
	glm::vec4 tangent;
};



static std::vector<vertex> g_opaque_verts, g_trans_verts, g_water_verts;
static std::vector<uint32_t> g_opaque_indices, g_trans_indices, g_water_indices;
static std::vector<opaque_model_data> g_opaque_data;
static std::vector<transparent_model_data> g_trans_data, g_water_data;

// generated function
static void compute_tangents(std::vector<vertex>& verts, const std::vector<uint32_t>& indices)
{
	std::vector<glm::vec3> tan(verts.size(), glm::vec3(0.0f));
	std::vector<glm::vec3> bitan(verts.size(), glm::vec3(0.0f));

	// 1. For each triangle: find the directions of +U and +V on its surface
	for (size_t i = 0; i + 2 < indices.size(); i += 3) {
		uint32_t i0 = indices[i], i1 = indices[i + 1], i2 = indices[i + 2];

		glm::vec3 e1 = verts[i1].position - verts[i0].position;   // triangle edges in 3D
		glm::vec3 e2 = verts[i2].position - verts[i0].position;
		glm::vec2 d1 = verts[i1].uv - verts[i0].uv;               // same edges in UV space
		glm::vec2 d2 = verts[i2].uv - verts[i0].uv;

		float det = d1.x * d2.y - d2.x * d1.y;
		if (std::abs(det) < 1e-8f)
			continue;
		float r = 1.0f / det;

		glm::vec3 t = (e1 * d2.y - e2 * d1.y) * r;   // 3D direction where U increases
		glm::vec3 b = (e2 * d1.x - e1 * d2.x) * r;   // 3D direction where V increases

		// add to all 3 corners; shared vertices average over their triangles
		tan[i0] += t;   tan[i1] += t;   tan[i2] += t;
		bitan[i0] += b; bitan[i1] += b; bitan[i2] += b;
	}

	// 2. For each vertex: make the tangent perpendicular to the normal, normalise, find handedness
	for (size_t v = 0; v < verts.size(); ++v) {
		glm::vec3 n = glm::normalize(verts[v].normal);

		glm::vec3 t = tan[v] - n * glm::dot(n, tan[v]);
		if (glm::dot(t, t) < 1e-12f) {
			glm::vec3 axis = std::abs(n.x) < 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
			t = glm::cross(n, axis);
		}
		t = glm::normalize(t);

		// w = -1 if the UVs are mirrored here (bitangent opposite to cross(n, t))
		float w = glm::dot(glm::cross(n, t), bitan[v]) < 0.0f ? -1.0f : 1.0f;

		verts[v].tangent = glm::vec4(t, w);
	}
}

static void get_data_from_model(const char* path, std::vector<vertex>& verts, std::vector<uint32_t>& indices)
{
	verts = {};
	indices = {};

	happly::PLYData ply(path);

	happly::Element& v = ply.getElement("vertex");
	std::vector<float> x = v.getProperty<float>("x");
	std::vector<float> y = v.getProperty<float>("y");
	std::vector<float> z = v.getProperty<float>("z");
	std::vector<float> nx = v.getProperty<float>("nx");
	std::vector<float> ny = v.getProperty<float>("ny");
	std::vector<float> nz = v.getProperty<float>("nz");
	std::vector<float> s = v.getProperty<float>("s");
	std::vector<float> t = v.getProperty<float>("t");

	std::vector<std::vector<uint32_t>> faces = ply.getFaceIndices<uint32_t>();
	
	verts.resize(x.size());

	for (size_t i{}; i < x.size(); ++i) {
		verts[i] = { {x[i], y[i], z[i]}, {nx[i], ny[i], nz[i]}, {s[i], t[i]}, {} };
	}

	for (auto& f : faces) {
		for (size_t k = 1; k + 1 < f.size(); ++k) {
			indices.push_back(f[0]);
			indices.push_back(f[k]);
			indices.push_back(f[k+1]);
		}
	}

	compute_tangents(verts, indices);
}

void load_opaque(const char* path, textures_list textures)
{
	std::vector<vertex> verts;
	std::vector<uint32_t> indices;
	get_data_from_model(path, verts, indices);

	opaque_model_data data;
	data.vertex_start = g_opaque_verts.size();
	data.index_start = g_opaque_indices.size();
	data.textures = textures;
	
	g_opaque_verts.insert(g_opaque_verts.end(), verts.begin(), verts.end());
	g_opaque_indices.insert(g_opaque_indices.end(), indices.begin(), indices.end());
	
	data.vertex_end = g_opaque_verts.size() - 1;
	data.index_count = indices.size();

	g_opaque_data.emplace_back(data);
}

// shared by transparent and water: append one model to a bucket
static void load_untextured(const char* path, std::vector<vertex>& all_verts,
	std::vector<uint32_t>& all_indices, std::vector<transparent_model_data>& all_data)
{
	std::vector<vertex> verts;
	std::vector<uint32_t> indices;
	get_data_from_model(path, verts, indices);

	transparent_model_data data;
	data.vertex_start = all_verts.size();
	data.index_start = all_indices.size();

	all_verts.insert(all_verts.end(), verts.begin(), verts.end());
	all_indices.insert(all_indices.end(), indices.begin(), indices.end());

	data.vertex_end = all_verts.size() - 1;
	data.index_count = indices.size();

	all_data.emplace_back(data);
}

void load_transparent(const char* path)
{
	load_untextured(path, g_trans_verts, g_trans_indices, g_trans_data);
}

void load_water(const char* path)
{
	load_untextured(path, g_water_verts, g_water_indices, g_water_data);
}

struct draw_command { // in opengl spec
	uint32_t count;
	uint32_t instance_count;
	uint32_t first_index;
	int32_t base_vertex;
	uint32_t base_index;
};
static_assert(sizeof(draw_command) == 20);

struct gpu_buffers {
	GLuint vao = 0, vbo = 0, ebo = 0, indirect = 0, matrices = 0;
	GLsizei draw_count = 0;
};

static gpu_buffers g_opaque_gpu, g_trans_gpu, g_water_gpu;
static GLuint g_albedo_array = 0, g_normal_array = 0, g_ao_array = 0, g_roughness_array = 0, g_emissive_array = 0;

static void define_attrib(GLint vao, GLuint location, GLuint components, size_t offset) {
	glEnableVertexArrayAttrib(vao, location);
	glVertexArrayAttribFormat(vao, location, components, GL_FLOAT, GL_FALSE, (GLuint)offset);
	glVertexArrayAttribBinding(vao, location, 0);
}

static gpu_buffers create_buffers(const std::vector<vertex>& verts, 
	const std::vector<uint32_t>& indices, const std::vector<draw_command>& commands, const std::vector<glm::mat4>& matrices) {
	
	gpu_buffers b;
	b.draw_count = commands.size();

	assert(!commands.empty());

	glCreateBuffers(1, &b.vbo);
	glNamedBufferStorage(b.vbo, verts.size() * sizeof(vertex), verts.data(), GL_NONE_BIT); // doenst bind to global state (safer)

	glCreateBuffers(1, &b.ebo);
	glNamedBufferStorage(b.ebo, indices.size() * sizeof(uint32_t), indices.data(), GL_NONE_BIT);

	glCreateBuffers(1, &b.indirect);
	glNamedBufferStorage(b.indirect, commands.size() * sizeof(draw_command), commands.data(), GL_DYNAMIC_STORAGE_BIT); 
	// dynamic storage bit so we can draw front to back 

	glCreateBuffers(1, &b.matrices);
	glNamedBufferStorage(b.matrices, matrices.size() * sizeof(glm::mat4), matrices.data(), GL_DYNAMIC_STORAGE_BIT);

	glCreateVertexArrays(1, &b.vao);
	glVertexArrayVertexBuffer(b.vao, 0, b.vbo, 0, sizeof(vertex));
	glVertexArrayElementBuffer(b.vao, b.ebo);

	define_attrib(b.vao, 0, 3, offsetof(vertex, position));
	define_attrib(b.vao, 1, 3, offsetof(vertex, normal));
	define_attrib(b.vao, 2, 2, offsetof(vertex, uv));
	define_attrib(b.vao, 3, 4, offsetof(vertex, tangent));
	
	return b;
}

static GLuint create_texture_array(GLenum internal_format, int layers) {
	GLuint tex;
	glCreateTextures(GL_TEXTURE_2D_ARRAY, 1, &tex);
	glTextureStorage3D(tex, MIP_LEVELS, internal_format, TEX_SIZE, TEX_SIZE, layers); // array of images btw
	glTextureParameteri(tex, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_LINEAR_MIPMAP_LINEAR));
	glTextureParameteri(tex, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_LINEAR));
	glTextureParameteri(tex, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_REPEAT));
	glTextureParameteri(tex, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_REPEAT));
	glTextureParameterf(tex, GL_TEXTURE_MAX_ANISOTROPY, 16.0f);
	return tex;
}

static void fill_layer(GLuint array, int layer, const std::string& path, const unsigned char fallback[4]) {
	if (path.empty()) {
		glClearTexSubImage(array, 0, 0, 0, layer, TEX_SIZE, TEX_SIZE, 1, GL_RGBA, GL_UNSIGNED_BYTE, fallback);
		return;
	}
	int w, h, channels;
	stbi_set_flip_vertically_on_load(true);
	unsigned char* data = stbi_load(path.c_str(), &w, &h, &channels, STBI_rgb_alpha);
	assert(data && "failed to load path");
	assert(w == TEX_SIZE && h == TEX_SIZE);
	glTextureSubImage3D(array, 0, 0, 0, layer, TEX_SIZE, TEX_SIZE, 1, GL_RGBA, GL_UNSIGNED_BYTE, data);
	stbi_image_free(data);
}

void upload()
{
	std::vector<draw_command> opaque_cmds, trans_cmds, water_cmds;
	std::vector<glm::mat4> opaque_mats, trans_mats, water_mats;

	for (size_t i{}; i < g_opaque_data.size(); ++i) {
		const opaque_model_data& d = g_opaque_data[i];
		opaque_cmds.push_back({
			(uint32_t)d.index_count, 1,
			(uint32_t)d.index_start, (int32_t)d.vertex_start, (uint32_t)i
			});
		opaque_mats.push_back(glm::mat4(1.0f));
	}

	for (size_t i{}; i < g_trans_data.size(); ++i) {
		const auto& d = g_trans_data[i];
		trans_cmds.push_back({ (uint32_t)d.index_count, 1,
							   (uint32_t)d.index_start, (int32_t)d.vertex_start, (uint32_t)i });
		trans_mats.push_back(glm::mat4(1.0f));
	}

	for (size_t i{}; i < g_water_data.size(); ++i) {
		const auto& d = g_water_data[i];
		water_cmds.push_back({ (uint32_t)d.index_count, 1,
							   (uint32_t)d.index_start, (int32_t)d.vertex_start, (uint32_t)i });
		water_mats.push_back(glm::mat4(1.0f));
	}

	g_opaque_gpu = create_buffers(g_opaque_verts, g_opaque_indices, opaque_cmds, opaque_mats);
	g_trans_gpu = create_buffers(g_trans_verts, g_trans_indices, trans_cmds, trans_mats);
	g_water_gpu = create_buffers(g_water_verts, g_water_indices, water_cmds, water_mats);

	const int layers = (int)g_opaque_data.size();
	if (layers > 0) {
		g_albedo_array = create_texture_array(GL_SRGB8_ALPHA8, layers);
		g_emissive_array = create_texture_array(GL_SRGB8_ALPHA8, layers);
		g_normal_array = create_texture_array(GL_RGBA8, layers);
		g_ao_array = create_texture_array(GL_R8, layers);
		g_roughness_array = create_texture_array(GL_R8, layers);
		const unsigned char white[4] = { 255, 255, 255, 255 };
		const unsigned char black[4] = { 0,   0,   0, 255 };
		const unsigned char flat_nrm[4] = { 128, 128, 255, 255 };
		for (int i = 0; i < layers; ++i) {
			const textures_list& t = g_opaque_data[i].textures;

			fill_layer(g_albedo_array, i, t.albedo, white);
			fill_layer(g_emissive_array, i, t.emissive, black);
			fill_layer(g_normal_array, i, t.normal, flat_nrm);
			fill_layer(g_ao_array, i, t.ambient_occlusion, white);
			fill_layer(g_roughness_array, i, t.roughness, white);
		}
		glGenerateTextureMipmap(g_albedo_array);
		glGenerateTextureMipmap(g_emissive_array);
		glGenerateTextureMipmap(g_normal_array);
		glGenerateTextureMipmap(g_ao_array);
		glGenerateTextureMipmap(g_roughness_array);
	}
	g_opaque_verts = {}; g_opaque_indices = {};
	g_trans_verts = {}; g_trans_indices = {};
	g_water_verts = {}; g_water_indices = {};
}

static void bind_textures()
{
	glBindTextureUnit(0, g_albedo_array);
	glBindTextureUnit(1, g_normal_array);
	glBindTextureUnit(2, g_ao_array);
	glBindTextureUnit(3, g_roughness_array);
	glBindTextureUnit(4, g_emissive_array);
}

void draw_opaque()
{
	if (g_opaque_gpu.draw_count == 0) return;

	bind_textures();
	glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, g_opaque_gpu.matrices);
	glBindVertexArray(g_opaque_gpu.vao);
	glBindBuffer(GL_DRAW_INDIRECT_BUFFER, g_opaque_gpu.indirect);

	glMultiDrawElementsIndirect(GL_TRIANGLES, GL_UNSIGNED_INT, nullptr, g_opaque_gpu.draw_count, 0);
	glBindVertexArray(0);
}

void draw_transparent()
{
	if (g_trans_gpu.draw_count == 0) return;

	glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, g_trans_gpu.matrices);
	glBindVertexArray(g_trans_gpu.vao);
	glBindBuffer(GL_DRAW_INDIRECT_BUFFER, g_trans_gpu.indirect);

	glMultiDrawElementsIndirect(GL_TRIANGLES, GL_UNSIGNED_INT, nullptr, g_trans_gpu.draw_count, 0);

	glBindVertexArray(0);
}

void draw_water()
{
	if (g_water_gpu.draw_count == 0) return;

	glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, g_water_gpu.matrices);
	glBindVertexArray(g_water_gpu.vao);
	glBindBuffer(GL_DRAW_INDIRECT_BUFFER, g_water_gpu.indirect);

	glMultiDrawElementsIndirect(GL_TRIANGLES, GL_UNSIGNED_INT, nullptr, g_water_gpu.draw_count, 0);

	glBindVertexArray(0);
}

static void destroy_buffers(gpu_buffers& b)
{
	glDeleteVertexArrays(1, &b.vao);
	GLuint buffers[] = { b.vbo, b.ebo, b.indirect, b.matrices };
	glDeleteBuffers(4, buffers);
	b = {};
}

void cleanup()
{
	destroy_buffers(g_opaque_gpu);
	destroy_buffers(g_trans_gpu);
	destroy_buffers(g_water_gpu);

	GLuint textures[] = { g_albedo_array, g_normal_array, g_ao_array, g_roughness_array, g_emissive_array };
	glDeleteTextures(5, textures);
	g_albedo_array = g_normal_array = g_ao_array = g_roughness_array = g_emissive_array = 0;
}

void set_model_matrix(size_t index, const glm::mat4& m)
{
	glNamedBufferSubData(g_opaque_gpu.matrices, index * sizeof(glm::mat4), sizeof(glm::mat4), &m);
}

void set_visible(size_t index, bool visible)
{
	uint32_t count = visible ? 1u : 0u;
	glNamedBufferSubData(g_opaque_gpu.indirect,
		index * sizeof(draw_command) + offsetof(draw_command, instance_count),
		sizeof(uint32_t), &count);
}

void set_water_model_matrix(const glm::mat4& m)
{
	glNamedBufferSubData(g_water_gpu.matrices, 0, sizeof(glm::mat4), &m);
}
