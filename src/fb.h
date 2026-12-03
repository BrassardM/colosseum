#include <glbinding/gl/gl.h>
#include <vector>
using namespace gl;
#pragma once
struct fb {
	GLuint fbo = 0;
	std::vector<GLuint> colors;
	GLuint depth = 0;
	size_t width = 0, height = 0;
	std::vector<GLenum> formats;
	GLenum filter;
};

fb create_fb(size_t width, size_t height, const std::vector<GLenum>& formats, bool depth = true, GLenum filter = GL_NEAREST);
void destroy_fb(fb& framebuffer);
void resize_fb(fb& framebuffer, size_t width, size_t height);

void bind_framebuffer(const fb& framebuffer);
void bind_default_fb(size_t width, size_t height);

void draw_fullscreen();

void create_fullscreen();
void destroy_fullscreen();
