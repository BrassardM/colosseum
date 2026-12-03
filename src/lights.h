#pragma once
#include <glbinding/gl/gl.h>
#include <glm/glm.hpp>
#include <cstdint>
using namespace gl;

enum class light_type { point = 0, spot = 1, directional = 2 };

void add_light(light_type type, glm::vec3 position, glm::vec3 color, float brightness, float radius, 
	glm::vec3 direction = { 0, -1, 0 }, float inner_deg = 20.0f, float outer_deg = 30.0f);
GLuint upload_lights();
