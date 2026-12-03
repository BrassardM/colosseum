#include "lights.h"
#include <vector>
#include <cassert>

// GPU layout: must match the Light struct in the lighting shader (std430, 4 x vec4)
struct gpu_light {
	glm::vec4 position_radius;   // xyz = position,  w = radius
	glm::vec4 color_brightness;  // rgb = colour,    a = brightness
	glm::vec4 direction_type;    // xyz = direction, w = type (0 point, 1 spot, 2 directional)
	glm::vec4 spot_angles;       // x = cos(inner),  y = cos(outer)
};
static_assert(sizeof(gpu_light) == 64, "must match the GLSL struct");

static std::vector<gpu_light> g_lights;

void add_light(light_type type, glm::vec3 position, glm::vec3 color, float brightness, float radius,
	glm::vec3 direction, float inner_deg, float outer_deg)
{
	assert(inner_deg <= outer_deg && "inner cone must be inside the outer cone");

	// the shader compares cos(angle) values: precompute them once here
	float cos_inner = glm::cos(glm::radians(inner_deg));
	float cos_outer = glm::cos(glm::radians(outer_deg));

	g_lights.push_back({
		glm::vec4(position, radius),
		glm::vec4(color, brightness),
		glm::vec4(glm::normalize(direction), float(type)),
		glm::vec4(cos_inner, cos_outer, 0.0f, 0.0f),
		});
}

GLuint upload_lights()
{
	GLuint ssbo;
	glCreateBuffers(1, &ssbo);
	glNamedBufferStorage(ssbo, g_lights.size() * sizeof(gpu_light), g_lights.data(), GL_NONE_BIT);

	g_lights = {};
	return ssbo;
}