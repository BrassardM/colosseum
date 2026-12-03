#include <cstdint>
#include <string>
#include <glm/glm.hpp>
#pragma once
// loading from disk to memory
struct textures_list {
	std::string albedo, ambient_occlusion, normal, emissive, roughness;
};

void load_opaque(const char* path, textures_list textures);
void load_transparent(const char* path);
void load_water(const char* path);

// upload data into buffer
void upload();

void draw_opaque();
void draw_transparent();
void draw_water();

void cleanup();

void set_model_matrix(size_t index, const glm::mat4& m);
void set_visible(size_t index, bool visible);

void set_water_model_matrix(const glm::mat4& m);