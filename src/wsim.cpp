#include "wsim.h"
#include "shader.h"

static constexpr int SIZE = 512;
static constexpr float STEP = 1.0f / 60.0f;
static constexpr int MAX_STEPS_PER_FRAME = 4;
static constexpr size_t MAX_POKES = 16;

static GLuint tex[2] = {}; // ping pong
static bool current = 0;
static GLuint program = 0;
static float accum = 0.0f;
static std::vector<glm::vec4> pokes; // x z radius strength

void create_water_sim()
{
	glCreateTextures(GL_TEXTURE_2D, 2, tex);
	for (GLuint t : tex) {
		glTextureStorage2D(t, 1, GL_RGBA16F, SIZE, SIZE);
		glTextureParameteri(t, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_LINEAR));
		glTextureParameteri(t, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_LINEAR));
		glTextureParameteri(t, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
		glTextureParameteri(t, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
		const float zero[4] = { 0, 0, 0, 0 };
		glClearTexImage(t, 0, GL_RGBA, GL_FLOAT, zero);
	}
	reload_water_sim_shader();
}

void reload_water_sim_shader()
{
	glDeleteProgram(program);
	program = load_compute_shader("wsim.comp.glsl");
}

void destroy_water_sim()
{
	glDeleteProgram(program);
	glDeleteTextures(2, tex);
	program = 0;
	tex[0] = 0;
	tex[1] = 0;
}

GLuint water_sim_texture() { return tex[(size_t)current]; }

void update_water_sim(float dt)
{
	accum += dt;
	int steps = 0;
	bind_shader(program);
	while (accum >= STEP && steps < MAX_STEPS_PER_FRAME) {
		size_t n = steps == 0 ? pokes.size() : 0;
		glUniform1i(0, n);
		if (n > 0) glUniform4fv(1, n, (float*)pokes.data());
		glBindImageTexture(0, tex[(size_t)current], 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA16F);
		glBindImageTexture(1, tex[(size_t)!current], 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA16F);
		glDispatchCompute(SIZE / 16, SIZE / 16, 1);
		glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);

		current = !current;
		accum -= STEP;
		++steps;
	}
	unbind_shader();

	if (steps > 0) pokes.clear();
	if (steps == MAX_STEPS_PER_FRAME) accum = 0.0f;
}

void add_water_poke(const glm::vec2 xz, float radius, float strength)
{
	if (pokes.size() < MAX_POKES) pokes.push_back(glm::vec4(xz.x, xz.y, radius, strength));
}