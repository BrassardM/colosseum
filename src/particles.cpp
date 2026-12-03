#include "particles.h"
#include <glbinding/gl/gl.h>
#include "shader.h"
#include <glm/gtc/type_ptr.hpp>

using namespace gl;
static GLuint vao = 0;
static GLuint program = 0;
static GLsizei count = 0;

void create_particles()
{
	glCreateVertexArrays(1, &vao);
}

void reload_particle_shader()
{
	glDeleteProgram(program);
	program = load_shader("particles.vertex.glsl", "particles.frag.glsl");
}

void draw_particles(const size_t n, const glm::mat4& view_proj, float time, float particle_size)
{
	glEnable(GL_PROGRAM_POINT_SIZE); // allows program to set point size
	bind_shader(program);
	glUniformMatrix4fv(0, 1, GL_FALSE, glm::value_ptr(view_proj));
	glUniform1f(1, time);
	glUniform1f(2, particle_size);
	glBindVertexArray(vao);
	glDrawArrays(GL_POINTS, 0, n);
	glBindVertexArray(0);
	unbind_shader();
	glDisable(GL_PROGRAM_POINT_SIZE);
}

void destroy_particles()
{
	glDeleteProgram(program);
	glDeleteVertexArrays(1, &vao);
}
