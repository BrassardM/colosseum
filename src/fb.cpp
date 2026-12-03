#include "fb.h"
#include <cassert>
static GLuint g_empty_vao = 0;

static GLuint create_screen_texture(GLenum format, size_t width, size_t height, GLenum filter) {
	GLuint tex;
	glCreateTextures(GL_TEXTURE_2D, 1, &tex);
	glTextureStorage2D(tex, 1, format, (GLsizei)width, (GLsizei)height); // 1 = no mipmaps btw
	glTextureParameteri(tex, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(filter));
	glTextureParameteri(tex, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(filter));
	glTextureParameteri(tex, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
	glTextureParameteri(tex, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
	return tex;
}

fb create_fb(size_t width, size_t height, const std::vector<GLenum>& formats, bool depth, GLenum filter)
{
	fb f;
	f.width = width;
	f.height = height;
	f.formats = formats;
	f.filter = filter;
	assert(width && height);
	glCreateFramebuffers(1, &f.fbo);
	std::vector<GLenum> draw_buffers;
	for (size_t i{}; i < formats.size(); ++i) {
		GLuint tex = create_screen_texture(formats[i], width, height, filter);
		GLenum attachment = static_cast<GLenum>(static_cast<unsigned>(GL_COLOR_ATTACHMENT0) + i);
		glNamedFramebufferTexture(f.fbo, attachment, tex, 0);
		f.colors.push_back(tex);
		draw_buffers.push_back(attachment);
	}
	if (!draw_buffers.empty()) {
		glNamedFramebufferDrawBuffers(f.fbo, draw_buffers.size(), draw_buffers.data());
	}
	if (depth) {
		f.depth = create_screen_texture(GL_DEPTH32F_STENCIL8, width, height, filter);
		glNamedFramebufferTexture(f.fbo, GL_DEPTH_STENCIL_ATTACHMENT, f.depth, 0);
	}
	GLenum status = glCheckNamedFramebufferStatus(f.fbo, GL_FRAMEBUFFER);
	assert(status == GL_FRAMEBUFFER_COMPLETE);

	return f;
}

void destroy_fb(fb& framebuffer)
{
	if (!framebuffer.colors.empty()) glDeleteTextures((GLsizei)framebuffer.colors.size(), framebuffer.colors.data());
	glDeleteTextures(1, &framebuffer.depth);
	glDeleteFramebuffers(1, &framebuffer.fbo);
	framebuffer.colors.clear();
	framebuffer.depth = 0;
	framebuffer.fbo = 0;
	framebuffer.filter = GL_NEAREST;
}

void resize_fb(fb& framebuffer, size_t width, size_t height)
{
	if (width == framebuffer.width && height == framebuffer.height)
		return;
	std::vector<GLenum> formats = framebuffer.formats;   // copy: destroy/create reuse the struct
	bool depth = framebuffer.depth != 0;
	GLenum filter = framebuffer.filter;
	destroy_fb(framebuffer);
	framebuffer = create_fb(width, height, formats, depth, filter);

}

void bind_framebuffer(const fb& framebuffer)
{
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.fbo);
	glViewport(0, 0, (GLsizei)framebuffer.width, (GLsizei)framebuffer.height);
}

void bind_default_fb(size_t width, size_t height)
{
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, (GLsizei)width, (GLsizei)height);
}

void draw_fullscreen()
{
	glBindVertexArray(g_empty_vao);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glBindVertexArray(0);
}

void create_fullscreen()
{
	glCreateVertexArrays(1, &g_empty_vao);
}

void destroy_fullscreen()
{
	glDeleteVertexArrays(1, &g_empty_vao);
	g_empty_vao = 0;
}
