#pragma once
#include <glm/glm.hpp>
void create_particles();
void reload_particle_shader();
void draw_particles(const size_t n, const glm::mat4& view_proj, float time, float particle_size);
void destroy_particles();