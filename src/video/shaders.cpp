/**
 * MIT License
 *
 * Copyright (c) 2020 Tim Felgentreff
 * Copyright (c) 2017 Augusto Ruiz
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "shaders.h"

#ifndef __APPLE__

#include "stratagus.h"

#include "filesystem.h"
#include "game.h"
#include "iolib.h"
#include "parameters.h"
#include "script.h"
#include "video.h"

#include <SDL3/SDL_opengl.h>
#include <SDL3/SDL_opengl_glext.h>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <regex>
#include <vector>

// Avoiding the use of GLEW or some extensions handler
PFNGLCREATESHADERPROC glCreateShader;
PFNGLSHADERSOURCEPROC glShaderSource;
PFNGLCOMPILESHADERPROC glCompileShader;
PFNGLGETSHADERIVPROC glGetShaderiv;
PFNGLGETSHADERINFOLOGPROC glGetShaderInfoLog;
PFNGLDELETESHADERPROC glDeleteShader;
PFNGLATTACHSHADERPROC glAttachShader;
PFNGLCREATEPROGRAMPROC glCreateProgram;
PFNGLLINKPROGRAMPROC glLinkProgram;
PFNGLDELETEPROGRAMPROC glDeleteProgram;
PFNGLBINDATTRIBLOCATIONPROC glBindAttribLocation;
PFNGLGETPROGRAMIVPROC glGetProgramiv;
PFNGLGETPROGRAMINFOLOGPROC glGetProgramInfoLog;
PFNGLUSEPROGRAMPROC glUseProgram;

PFNGLGETUNIFORMLOCATIONPROC glGetUniformLocation;
PFNGLUNIFORM1IPROC glUniform1i;
PFNGLUNIFORM2FPROC glUniform2f;
PFNGLUNIFORMMATRIX4FVPROC glUniformMatrix4fv;

PFNGLGETATTRIBLOCATIONPROC glGetAttribLocation;
PFNGLVERTEXATTRIB4FPROC glVertexAttrib4f;

#ifdef WIN32
#define CCONV __stdcall
#else
#define CCONV
#endif

void (CCONV *lazyGlBegin)(GLenum);
void (CCONV *lazyGlEnd)(void);
void (CCONV *lazyGlTexCoord2f)(GLfloat, GLfloat);
void (CCONV *lazyGlVertex2f)(GLfloat, GLfloat);
void (CCONV *lazyGlGetIntegerv)(GLenum, GLint*);
void (CCONV *lazyGlViewport)(GLint, GLint, GLsizei, GLsizei);
void (CCONV *lazyGlBindTexture)(GLenum, GLuint);
PFNGLACTIVETEXTUREPROC lazyGlActiveTexture;

static std::regex invalidQuoteReplaceRegex("\"([a-zA-Z0-9 -\\.]+)\"");

const char* CRT =
#include "./shaders/crt.glsl"
;
const char* VHS =
#include "./shaders/vhs.glsl"
;
const char* xBRZ =
#include "./shaders/xbrz.glsl"
;

static GLuint compileShader(const char* source, GLuint shaderType) {
	// Create ID for shader
	GLuint result = glCreateShader(shaderType);
	// Define shader text
	glShaderSource(result, 1, &source, nullptr);
	// Compile shader
	glCompileShader(result);

	// Check vertex shader for errors
	GLint shaderCompiled = GL_FALSE;
	glGetShaderiv( result, GL_COMPILE_STATUS, &shaderCompiled );
	if( shaderCompiled != GL_TRUE ) {
		std::cout << "Error during compilation: " << result << "!" << std::endl;
		GLint logLength;
		glGetShaderiv(result, GL_INFO_LOG_LENGTH, &logLength);
		if (logLength > 0) {
			GLchar *log = (GLchar*)malloc(logLength);
			glGetShaderInfoLog(result, logLength, &logLength, log);
			std::cout << "Shader compile log: " << log << std::endl;
			free(log);
		}
		glDeleteShader(result);
		result = 0;
	} else {
		std::cout << "Shader compiled correctly. Id = " << result << std::endl;
	}
	return result;
}

static GLuint compileProgramSource(std::string source) {
	GLuint programId = 0;
	GLuint vtxShaderId = 0;
	GLuint fragShaderId = 0;

	uint32_t offset = 0;
	std::smatch m;
	while (std::regex_search(source.cbegin() + offset, source.cend(), m, invalidQuoteReplaceRegex)) {
		uint32_t next_offset = offset + m.position() + m.length();
		for (std::string::iterator it = source.begin() + offset + m.position(); it < source.begin() + next_offset; it++) {
			if (*it == '"') {
				source.replace(it, it + 1, " ");
			} else if (*it == ' ') {
				source.replace(it, it + 1, "_");
			}
		}
		offset = next_offset;
	}

	vtxShaderId = compileShader((std::string("#define VERTEX\n") + source).c_str(), GL_VERTEX_SHADER);
	if (vtxShaderId) {
		fragShaderId = compileShader((std::string("#define FRAGMENT\n") + source).c_str(), GL_FRAGMENT_SHADER);
	}

	if(vtxShaderId && fragShaderId) {
		programId = glCreateProgram();
		// Associate shader with program
		glAttachShader(programId, vtxShaderId);
		glAttachShader(programId, fragShaderId);
		glBindAttribLocation(programId, 0, "VertexCoord");
		glLinkProgram(programId);

		// Check the status of the compile/link
		GLint logLen;
		glGetProgramiv(programId, GL_INFO_LOG_LENGTH, &logLen);
		if(logLen > 0) {
			char* log = (char*) malloc(logLen * sizeof(char));
			// Show any errors as appropriate
			glGetProgramInfoLog(programId, logLen, &logLen, log);
			std::cout << "Prog Info Log: " << std::endl << log << std::endl;
			free(log);
		}
		GLint linked = GL_FALSE;
		glGetProgramiv(programId, GL_LINK_STATUS, &linked);
		if (!linked) {
			glDeleteProgram(programId);
			programId = 0;
		}
	}
	if(vtxShaderId) {
		glDeleteShader(vtxShaderId);
	}
	if(fragShaderId) {
		glDeleteShader(fragShaderId);
	}
	return programId;
}

static GLuint compileProgram(const fs::path &shaderFile)
{
	std::ifstream f(shaderFile);
	std::string source((std::istreambuf_iterator<char>(f)),
						std::istreambuf_iterator<char>());
	std::cout << "[Shaders] Compiling shader: " << shaderFile << std::endl;
	return compileProgramSource(source);
}

// Discover filters at startup, but leave the GL compiler idle until a
// filter is selected. Ordinary OpenGL presentation needs no custom program.
struct Filter
{
	std::string name;
	const char *source = nullptr;
	fs::path file;
	GLuint program = 0;
};

static std::vector<Filter> filters;
static size_t currentShaderIdx = 0;

static void FindShaders()
{
	filters = {{"none"}, {"xBRZ", xBRZ}, {"CRT", CRT}, {"VHS", VHS}};
	const fs::path shaderPath = fs::path(StratagusLibPath) / "shaders";
	for (const auto &entry : ReadDataDirectory(shaderPath)) {
		if (entry.name.extension() == ".glsl") {
			filters.push_back({entry.name.string(), nullptr, shaderPath / entry.name});
		}
	}
}

bool RenderWithShader(SDL_Renderer *renderer, SDL_Window *window, SDL_Texture *texture)
{
	if (currentShaderIdx == 0) {
		return false;
	}
	const GLuint program = filters[currentShaderIdx].program;
	const auto props = SDL_GetTextureProperties(texture);
	const auto target = SDL_GetNumberProperty(props, SDL_PROP_TEXTURE_OPENGL_TEXTURE_TARGET_NUMBER, 0);
	const auto name = SDL_GetNumberProperty(props, SDL_PROP_TEXTURE_OPENGL_TEXTURE_NUMBER, 0);
	SDL_FRect viewport;
	int width, height;
	if (!program || !name || target != GL_TEXTURE_2D
	    || !SDL_GetRenderLogicalPresentationRect(renderer, &viewport)
	    || !SDL_GetWindowSizeInPixels(window, &width, &height)
	    || viewport.w <= 0 || viewport.h <= 0
	    || !SDL_RenderClear(renderer) || !SDL_FlushRenderer(renderer)
	    || !SDL_GL_GetCurrentContext()) {
		return false;
	}

	// SDL3 exposes native texture properties instead of SDL_GL_BindTexture.
	// Flush before borrowing the GL context and restore the previous bindings.
	GLint oldProgram, oldUnit, oldTexture, oldViewport[4];
	lazyGlGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);
	lazyGlGetIntegerv(GL_VIEWPORT, oldViewport);
	lazyGlGetIntegerv(GL_ACTIVE_TEXTURE, &oldUnit);
	lazyGlActiveTexture(GL_TEXTURE0);
	lazyGlGetIntegerv(GL_TEXTURE_BINDING_2D, &oldTexture);
	lazyGlBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(name));
	lazyGlViewport(static_cast<GLint>(viewport.x), static_cast<GLint>(height - viewport.y - viewport.h),
	               static_cast<GLsizei>(viewport.w), static_cast<GLsizei>(viewport.h));

	glUseProgram(program);
	glUniform1i(glGetUniformLocation(program, "Texture"), 0);
	glUniform1i(glGetUniformLocation(program, "FrameDirection"), 1);
	glUniform1i(glGetUniformLocation(program, "FrameCount"), static_cast<GLint>(FrameCounter));
	glUniform2f(glGetUniformLocation(program, "OutputSize"), viewport.w, viewport.h);
	glUniform2f(glGetUniformLocation(program, "TextureSize"), static_cast<float>(Video.Width), static_cast<float>(Video.Height));
	glUniform2f(glGetUniformLocation(program, "InputSize"), static_cast<float>(Video.Width), static_cast<float>(Video.Height));
	// Write a deterministic top-left projection instead of borrowing the
	// previous SDL draw's transformation matrices.
	const GLfloat matrix[16] = {2.f / viewport.w, 0, 0, 0, 0, -2.f / viewport.h, 0, 0,
	                            0, 0, -1, 0, -1, 1, 0, 1};
	glUniformMatrix4fv(glGetUniformLocation(program, "MVPMatrix"), 1, GL_FALSE, matrix);
	const auto texCoord = glGetAttribLocation(program, "TexCoord");
	const auto drawVertex = [texCoord](float x, float y, float u, float v) {
		if (texCoord >= 0) {
			glVertexAttrib4f(texCoord, u, v, 0, 1);
		}
		lazyGlTexCoord2f(u, v);
		lazyGlVertex2f(x, y);
	};
	const auto u = SDL_GetFloatProperty(props, SDL_PROP_TEXTURE_OPENGL_TEX_W_FLOAT, 1.f);
	const auto v = SDL_GetFloatProperty(props, SDL_PROP_TEXTURE_OPENGL_TEX_H_FLOAT, 1.f);
	lazyGlBegin(GL_TRIANGLE_STRIP);
	drawVertex(0, 0, 0, 0);
	drawVertex(viewport.w, 0, u, 0);
	drawVertex(0, viewport.h, 0, v);
	drawVertex(viewport.w, viewport.h, u, v);
	lazyGlEnd();

	glUseProgram(oldProgram);
	lazyGlBindTexture(GL_TEXTURE_2D, oldTexture);
	lazyGlActiveTexture(oldUnit);
	lazyGlViewport(oldViewport[0], oldViewport[1], oldViewport[2], oldViewport[3]);
	return true;
}

/**
** <b>Description</b>
**
**  Get the active shader.
**
** Example:
**
** <div class="example"><code>shader_name = <strong>GetShader</strong>()
**	print(shader_name)</code></div>
*/
static int CclGetShader(lua_State *l) {
	LuaCheckArgs(l, 0);
	if (filters.empty()) {
		lua_pushnil(l);
	} else {
		lua_pushstring(l, filters[currentShaderIdx].name.c_str());
	}
	return 1;
}

/**
** <b>Description</b>
**
**  Apply a shader.
**
** Example:
**
** <div class="example"><code>-- Apply a VHS shader
**	<strong>SetShader</strong>("VHS")</code></div>
*/
static int CclSetShader(lua_State *l) {
	LuaCheckArgs(l, 1);
	const std::string_view shaderName = LuaToString(l, 1);
	for (size_t i = 0; i < filters.size(); ++i) {
		auto &filter = filters[i];
		if (filter.name != shaderName) {
			continue;
		}
		if (i != 0 && !filter.program) {
			if (!SDL_FlushRenderer(TheRenderer) || !SDL_GL_GetCurrentContext()) {
				break;
			}
			filter.program = filter.source ? compileProgramSource(filter.source) : compileProgram(filter.file);
			if (!filter.program) {
				break;
			}
		}
		currentShaderIdx = i;
		std::cout << "SetShader: " << filter.name << std::endl;
		lua_pushboolean(l, 1);
		return 1;
	}
	currentShaderIdx = 0;
	lua_pushboolean(l, 0);
	return 1;
}

/**
** <b>Description</b>
**
**  Get the list of shaders.
**
** Example:
**
** <div class="example"><code>shaders = <strong>GetShaderNames</strong>()
**	for i,name in ipairs(shaders) do
**		print(name)
**	end</code></div>
*/
static int CclGetShaderNames(lua_State *l) {
	LuaCheckArgs(l, 0);
	lua_newtable(l);
	for (size_t i = 0; i < filters.size(); ++i) {
		lua_pushstring(l, filters[i].name.c_str());
		lua_rawseti(l, -2, i + 1);
	}
	return 1;
}

bool LoadShaderExtensions()
{
	glCreateShader = reinterpret_cast<decltype(glCreateShader)>(SDL_GL_GetProcAddress("glCreateShader"));
	glShaderSource = reinterpret_cast<decltype(glShaderSource)>(SDL_GL_GetProcAddress("glShaderSource"));
	glCompileShader = reinterpret_cast<decltype(glCompileShader)>(SDL_GL_GetProcAddress("glCompileShader"));
	glGetShaderiv = reinterpret_cast<decltype(glGetShaderiv)>(SDL_GL_GetProcAddress("glGetShaderiv"));
	glGetShaderInfoLog = reinterpret_cast<decltype(glGetShaderInfoLog)>(SDL_GL_GetProcAddress("glGetShaderInfoLog"));
	glDeleteShader = reinterpret_cast<decltype(glDeleteShader)>(SDL_GL_GetProcAddress("glDeleteShader"));
	glAttachShader = reinterpret_cast<decltype(glAttachShader)>(SDL_GL_GetProcAddress("glAttachShader"));
	glCreateProgram = reinterpret_cast<decltype(glCreateProgram)>(SDL_GL_GetProcAddress("glCreateProgram"));
	glLinkProgram = reinterpret_cast<decltype(glLinkProgram)>(SDL_GL_GetProcAddress("glLinkProgram"));
	glDeleteProgram = reinterpret_cast<decltype(glDeleteProgram)>(SDL_GL_GetProcAddress("glDeleteProgram"));
	glBindAttribLocation = reinterpret_cast<decltype(glBindAttribLocation)>(SDL_GL_GetProcAddress("glBindAttribLocation"));
	glGetProgramiv = reinterpret_cast<decltype(glGetProgramiv)>(SDL_GL_GetProcAddress("glGetProgramiv"));
	glGetProgramInfoLog = reinterpret_cast<decltype(glGetProgramInfoLog)>(SDL_GL_GetProcAddress("glGetProgramInfoLog"));
	glUseProgram = reinterpret_cast<decltype(glUseProgram)>(SDL_GL_GetProcAddress("glUseProgram"));
	glGetUniformLocation = reinterpret_cast<decltype(glGetUniformLocation)>(SDL_GL_GetProcAddress("glGetUniformLocation"));
	glUniform1i = reinterpret_cast<decltype(glUniform1i)>(SDL_GL_GetProcAddress("glUniform1i"));
	glUniform2f = reinterpret_cast<decltype(glUniform2f)>(SDL_GL_GetProcAddress("glUniform2f"));
	glUniformMatrix4fv = reinterpret_cast<decltype(glUniformMatrix4fv)>(SDL_GL_GetProcAddress("glUniformMatrix4fv"));
	glGetAttribLocation = reinterpret_cast<decltype(glGetAttribLocation)>(SDL_GL_GetProcAddress("glGetAttribLocation"));
	glVertexAttrib4f = reinterpret_cast<decltype(glVertexAttrib4f)>(SDL_GL_GetProcAddress("glVertexAttrib4f"));
	lazyGlBegin = reinterpret_cast<decltype(lazyGlBegin)>(SDL_GL_GetProcAddress("glBegin"));
	lazyGlEnd = reinterpret_cast<decltype(lazyGlEnd)>(SDL_GL_GetProcAddress("glEnd"));
	lazyGlTexCoord2f = reinterpret_cast<decltype(lazyGlTexCoord2f)>(SDL_GL_GetProcAddress("glTexCoord2f"));
	lazyGlVertex2f = reinterpret_cast<decltype(lazyGlVertex2f)>(SDL_GL_GetProcAddress("glVertex2f"));
	lazyGlGetIntegerv = reinterpret_cast<decltype(lazyGlGetIntegerv)>(SDL_GL_GetProcAddress("glGetIntegerv"));
	lazyGlViewport = reinterpret_cast<decltype(lazyGlViewport)>(SDL_GL_GetProcAddress("glViewport"));
	lazyGlBindTexture = reinterpret_cast<decltype(lazyGlBindTexture)>(SDL_GL_GetProcAddress("glBindTexture"));
	lazyGlActiveTexture = reinterpret_cast<decltype(lazyGlActiveTexture)>(SDL_GL_GetProcAddress("glActiveTexture"));

	if (glCreateShader && glShaderSource && glCompileShader && glGetShaderiv &&
	    glGetShaderInfoLog && glDeleteShader && glAttachShader && glCreateProgram &&
	    glLinkProgram && glDeleteProgram && glBindAttribLocation && glGetProgramiv &&
	    glGetProgramInfoLog && glUseProgram && glGetUniformLocation && glUniform1i &&
	    glUniform2f && glUniformMatrix4fv && glGetAttribLocation && glVertexAttrib4f &&
	    lazyGlBegin && lazyGlEnd && lazyGlTexCoord2f && lazyGlVertex2f &&
	    lazyGlGetIntegerv && lazyGlViewport && lazyGlBindTexture && lazyGlActiveTexture) {
		FindShaders();
	}
	lua_register(Lua, "GetShaderNames", CclGetShaderNames);
	lua_register(Lua, "GetShader", CclGetShader);
	lua_register(Lua, "SetShader", CclSetShader);
	return !filters.empty();
}

#endif
