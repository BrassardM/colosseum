#pragma once
#include <glbinding/gl/gl.h>
#include <string>
#include <vector>

using namespace gl;

// Returns the program id, or 0 if compiling/linking failed (errors are printed).
// `defines` are inserted after the #version line, e.g. {"FORWARD_PASS"}.
GLuint load_shader(const char* vertex_path, const char* fragment_path,
    const std::vector<std::string>& defines = {});

GLuint load_compute_shader(const char* compute_path,
    const std::vector<std::string>& defines = {});

inline void bind_shader(GLuint program) { glUseProgram(program); }
inline void unbind_shader() { glUseProgram(0); }