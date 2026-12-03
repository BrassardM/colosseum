#include <glm/glm.hpp>
#pragma once
void reset_positions();
glm::mat4 get_view(glm::vec3& push, glm::vec2& orientation, bool noclip, float delta_time);
glm::vec3 get_eye_position();