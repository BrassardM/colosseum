#pragma once
#include <glbinding/gl/gl.h>
#include <glm/glm.hpp>

using namespace gl;

void create_water_sim();
void reload_water_sim_shader();
void destroy_water_sim();
GLuint water_sim_texture();
void update_water_sim(float dt);
void add_water_poke(const glm::vec2 xz, float radius, float strength);