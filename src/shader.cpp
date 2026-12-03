#include "shader.h"
#include <iostream>
#include <ext/utils.hpp>
#include <set>
#include <sstream>

static std::string resolve_includes(const std::string& source, const std::string& dir,
	std::set<std::string>& included)
{
	std::istringstream in(source);
	std::string out, line;
	while (std::getline(in, line)) {
		size_t pos = line.find("#include");
		if (pos != std::string::npos && line.find_first_not_of(" \t") == pos) {
			size_t a = line.find('"', pos);
			size_t b = line.find('"', a + 1);
			std::string file = dir + line.substr(a + 1, b - a - 1);
			if (included.insert(file).second)   // each file only once, like #pragma once
				out += resolve_includes(readFile(file.c_str()), dir, included);
			continue;
		}
		out += line + "\n";
	}
	return out;
}

static std::string directory_of(const char* path)
{
	std::string p = path;
	size_t slash = p.find_last_of("/\\");
	return slash == std::string::npos ? "" : p.substr(0, slash + 1);
}

static std::string add_defines(const std::string& source, const std::vector<std::string>& defines)
{
	if (defines.empty())
		return source;

	std::string block;
	for (const auto& d : defines)
		block += "#define " + d + "\n";

	size_t version = source.find("#version");
	if (version == std::string::npos)
		return block + source;

	size_t line_end = source.find('\n', version);
	if (line_end == std::string::npos)
		return source + "\n" + block;

	return source.substr(0, line_end + 1) + block + source.substr(line_end + 1);
}

static GLuint compile_stage(GLenum type, const char* path, const std::vector<std::string>& defines)
{
	std::set<std::string> included;
	std::string code = add_defines(resolve_includes(readFile(path), directory_of(path), included), defines);

	if (code.empty())
		return 0;

	GLuint shader = glCreateShader(type);
	const char* src = code.c_str();
	glShaderSource(shader, 1, &src, nullptr);
	glCompileShader(shader);

	GLint ok = 0;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		GLchar log[1024];
		glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
		std::cerr << "Shader \"" << path << "\" compile error:\n" << log << std::endl;
		glDeleteShader(shader);
		return 0;
	}
	return shader;
}

static GLuint link_program(std::initializer_list<GLuint> stages, const char* name)
{
	for (GLuint s : stages)
		if (s == 0) {
			for (GLuint t : stages) if (t) glDeleteShader(t);
			return 0;
		}

	GLuint program = glCreateProgram();
	for (GLuint s : stages)
		glAttachShader(program, s);
	glLinkProgram(program);

	for (GLuint s : stages) {
		glDetachShader(program, s);
		glDeleteShader(s);
	}

	GLint ok = 0;
	glGetProgramiv(program, GL_LINK_STATUS, &ok);
	if (!ok) {
		GLchar log[1024];
		glGetProgramInfoLog(program, sizeof(log), nullptr, log);
		std::cerr << "Program \"" << name << "\" link error:\n" << log << std::endl;
		glDeleteProgram(program);
		return 0;
	}
	return program;
}

GLuint load_shader(const char* vertex_path, const char* fragment_path,
	const std::vector<std::string>& defines)
{
	return link_program({ compile_stage(GL_VERTEX_SHADER,   vertex_path,   defines),
						  compile_stage(GL_FRAGMENT_SHADER, fragment_path, defines) },
		fragment_path);
}

GLuint load_compute_shader(const char* compute_path, const std::vector<std::string>& defines)
{
	return link_program({ compile_stage(GL_COMPUTE_SHADER, compute_path, defines) }, compute_path);
}