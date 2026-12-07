#pragma once
// =============================================================================
// GLLoader：手写 OpenGL 函数加载器（不依赖 GLAD/GLEW）
//
// 为什么手写：
//   1. 只需要 OpenGL 4.5 core 的一部分函数，GLAD 生成的文件反而更大；
//   2. 保持零第三方生成代码，函数表一眼可见。
// 代价：
//   1. 新增 GL 调用时必须在下面的 GE_GL_FUNCTION_LIST 里补一行；
//   2. 这是 **Engine 私有实现细节**，绝对不要出现在 Include/ 下的公共头里。
//
// 阶段 06 引入 RHI 后，本文件会下沉为 OpenGL Backend 的内部实现。
// =============================================================================
#include <cstddef>
#include <cstdint>

#if defined(_WIN32) && defined(_M_IX86)
#define GE_GL_APIENTRY __stdcall
#else
#define GE_GL_APIENTRY
#endif

namespace ge::gl
{
    // ---- 只定义用得到的 GL 基础类型，避免引入 <GL/gl.h> 与系统头冲突 ----
    using GLenum = unsigned int;
    using GLboolean = unsigned char;
    using GLbitfield = unsigned int;
    using GLint = int;
    using GLuint = unsigned int;
    using GLsizei = int;
    using GLfloat = float;
    using GLchar = char;
    using GLsizeiptr = std::ptrdiff_t;
    using GLintptr = std::ptrdiff_t;

    // ---- 用到的常量（数值来自 OpenGL 规范）----
    constexpr GLenum GL_VENDOR = 0x1F00;
    constexpr GLenum GL_RENDERER = 0x1F01;
    constexpr GLenum GL_VERSION = 0x1F02;
    constexpr GLenum GL_SHADING_LANGUAGE_VERSION = 0x8B8C;

    // 布尔/缓冲目标/用途
    constexpr GLboolean GL_FALSE = 0;
    constexpr GLboolean GL_TRUE = 1;
    constexpr GLenum GL_ARRAY_BUFFER = 0x8892;
    constexpr GLenum GL_ELEMENT_ARRAY_BUFFER = 0x8893;
    constexpr GLenum GL_UNIFORM_BUFFER = 0x8A11;
    constexpr GLenum GL_STATIC_DRAW = 0x88E4;
    constexpr GLenum GL_DYNAMIC_DRAW = 0x88E8;

    // 图元拓扑
    constexpr GLenum GL_POINTS = 0x0000;
    constexpr GLenum GL_LINES = 0x0001;
    constexpr GLenum GL_TRIANGLES = 0x0004;
    constexpr GLenum GL_TRIANGLE_STRIP = 0x0005;

    // 着色器
    constexpr GLenum GL_VERTEX_SHADER = 0x8B31;
    constexpr GLenum GL_FRAGMENT_SHADER = 0x8B30;
    constexpr GLenum GL_COMPILE_STATUS = 0x8B81;
    constexpr GLenum GL_LINK_STATUS = 0x8B82;
    constexpr GLenum GL_INFO_LOG_LENGTH = 0x8B84;

    // 顶点属性数据类型
    constexpr GLenum GL_FLOAT = 0x1406;
    constexpr GLenum GL_UNSIGNED_SHORT = 0x1403;
    constexpr GLenum GL_UNSIGNED_INT = 0x1405;

    // 固定功能状态
    constexpr GLenum GL_DEPTH_TEST = 0x0B71;
    constexpr GLenum GL_BLEND = 0x0BE2;
    constexpr GLenum GL_SRC_ALPHA = 0x0302;
    constexpr GLenum GL_ONE_MINUS_SRC_ALPHA = 0x0303;
    constexpr GLenum GL_CULL_FACE = 0x0B44;
    constexpr GLenum GL_BACK = 0x0405;
    constexpr GLenum GL_FRONT = 0x0404;
    constexpr GLenum GL_CCW = 0x0901;
    constexpr GLenum GL_LESS = 0x0201;
    constexpr GLenum GL_LEQUAL = 0x0203;

    // 清屏掩码
    constexpr GLbitfield GL_COLOR_BUFFER_BIT = 0x00004000;
    constexpr GLbitfield GL_DEPTH_BUFFER_BIT = 0x00000100;

    // 纹理
    constexpr GLenum GL_TEXTURE_2D = 0x0DE1;
    constexpr GLenum GL_TEXTURE0 = 0x84C0;
    constexpr GLenum GL_TEXTURE_MIN_FILTER = 0x2801;
    constexpr GLenum GL_TEXTURE_MAG_FILTER = 0x2800;
    constexpr GLenum GL_TEXTURE_WRAP_S = 0x2802;
    constexpr GLenum GL_TEXTURE_WRAP_T = 0x2803;
    constexpr GLenum GL_NEAREST = 0x2600;
    constexpr GLenum GL_LINEAR = 0x2601;
    constexpr GLenum GL_LINEAR_MIPMAP_LINEAR = 0x2703;
    constexpr GLenum GL_REPEAT = 0x2901;
    constexpr GLenum GL_CLAMP_TO_EDGE = 0x812F;
    constexpr GLenum GL_MIRRORED_REPEAT = 0x8370;
    constexpr GLenum GL_TEXTURE_MAG_FILTER_ALIAS = 0x2800;
    constexpr GLenum GL_UNPACK_ALIGNMENT = 0x0CF5;
    constexpr GLenum GL_PACK_ALIGNMENT = 0x0D05;

    // 像素格式
    constexpr GLenum GL_RGBA = 0x1908;
    constexpr GLenum GL_RGB = 0x1907;
    constexpr GLenum GL_RGBA8 = 0x8058;
    constexpr GLenum GL_RGBA16F = 0x881A;
    constexpr GLenum GL_SRGB8_ALPHA8 = 0x8C43;
    constexpr GLenum GL_UNSIGNED_BYTE = 0x1401;
    constexpr GLenum GL_DEPTH_COMPONENT = 0x1902;
    constexpr GLenum GL_DEPTH_COMPONENT24 = 0x81A6;

    // 帧缓冲
    constexpr GLenum GL_FRAMEBUFFER = 0x8D40;
    constexpr GLenum GL_RENDERBUFFER = 0x8D41;
    constexpr GLenum GL_COLOR_ATTACHMENT0 = 0x8CE0;
    constexpr GLenum GL_DEPTH_ATTACHMENT = 0x8D00;
    constexpr GLenum GL_FRAMEBUFFER_COMPLETE = 0x8CD5;
    constexpr GLenum GL_NONE = 0x0000;

    // ---- 函数清单：新增 GL 函数时在这里加一行 ----
    // 格式：X(返回类型, 去掉 "gl" 前缀的名字, 参数列表)
#define GE_GL_FUNCTION_LIST(X)                                                              \
    X(GLenum, GetError, ())                                                                 \
    X(void, Finish, ())                                                                     \
    X(const unsigned char*, GetString, (GLenum name))                                        \
    X(void, Viewport, (GLint x, GLint y, GLsizei width, GLsizei height))                    \
    X(void, ClearColor, (GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha))           \
    X(void, Clear, (GLbitfield mask))                                                        \
    X(void, Enable, (GLenum cap))                                                            \
    X(void, Disable, (GLenum cap))                                                           \
    X(void, DepthFunc, (GLenum func))                                                        \
    X(void, DepthMask, (GLboolean flag))                                                     \
    X(void, BlendFunc, (GLenum sfactor, GLenum dfactor))                                     \
    X(void, CullFace, (GLenum mode))                                                         \
    X(void, FrontFace, (GLenum mode))                                                        \
    X(void, GenBuffers, (GLsizei n, GLuint* buffers))                                        \
    X(void, DeleteBuffers, (GLsizei n, const GLuint* buffers))                               \
    X(void, BindBuffer, (GLenum target, GLuint buffer))                                      \
    X(void, BufferData, (GLenum target, GLsizeiptr size, const void* data, GLenum usage))    \
    X(void, BufferSubData, (GLenum target, GLintptr offset, GLsizeiptr size, const void* data)) \
    X(void, GenVertexArrays, (GLsizei n, GLuint* arrays))                                    \
    X(void, DeleteVertexArrays, (GLsizei n, const GLuint* arrays))                           \
    X(void, BindVertexArray, (GLuint array))                                                 \
    X(void, EnableVertexAttribArray, (GLuint index))                                         \
    X(void, DisableVertexAttribArray, (GLuint index))                                        \
    X(void, VertexAttribPointer, (GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void* pointer)) \
    X(void, VertexAttribDivisor, (GLuint index, GLuint divisor))                             \
    X(GLuint, CreateShader, (GLenum type))                                                   \
    X(void, ShaderSource, (GLuint shader, GLsizei count, const char* const* string, const GLint* length)) \
    X(void, CompileShader, (GLuint shader))                                                  \
    X(void, GetShaderiv, (GLuint shader, GLenum pname, GLint* params))                        \
    X(void, GetShaderInfoLog, (GLuint shader, GLsizei bufSize, GLsizei* length, char* infoLog)) \
    X(void, DeleteShader, (GLuint shader))                                                   \
    X(GLuint, CreateProgram, ())                                                             \
    X(void, AttachShader, (GLuint program, GLuint shader))                                    \
    X(void, LinkProgram, (GLuint program))                                                   \
    X(void, GetProgramiv, (GLuint program, GLenum pname, GLint* params))                      \
    X(void, GetProgramInfoLog, (GLuint program, GLsizei bufSize, GLsizei* length, char* infoLog)) \
    X(void, DeleteProgram, (GLuint program))                                                 \
    X(void, UseProgram, (GLuint program))                                                    \
    X(GLint, GetUniformLocation, (GLuint program, const char* name))                          \
    X(void, Uniform1i, (GLint location, GLint v0))                                           \
    X(void, Uniform1f, (GLint location, GLfloat v0))                                         \
    X(void, Uniform2f, (GLint location, GLfloat v0, GLfloat v1))                             \
    X(void, Uniform3f, (GLint location, GLfloat v0, GLfloat v1, GLfloat v2))                 \
    X(void, Uniform4f, (GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3))     \
    X(void, Uniform1fv, (GLint location, GLsizei count, const GLfloat* value))               \
    X(void, Uniform3fv, (GLint location, GLsizei count, const GLfloat* value))               \
    X(void, Uniform1iv, (GLint location, GLsizei count, const GLint* value))                 \
    X(void, UniformMatrix4fv, (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value)) \
    X(void, GenTextures, (GLsizei n, GLuint* textures))                                      \
    X(void, DeleteTextures, (GLsizei n, const GLuint* textures))                             \
    X(void, BindTexture, (GLenum target, GLuint texture))                                     \
    X(void, ActiveTexture, (GLenum texture))                                                  \
    X(void, TexImage2D, (GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void* pixels)) \
    X(void, TexSubImage2D, (GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const void* pixels)) \
    X(void, TexParameteri, (GLenum target, GLenum pname, GLint param))                        \
    X(void, GenerateMipmap, (GLenum target))                                                  \
    X(void, PixelStorei, (GLenum pname, GLint param))                                         \
    X(void, GenSamplers, (GLsizei count, GLuint* samplers))                                   \
    X(void, DeleteSamplers, (GLsizei count, const GLuint* samplers))                          \
    X(void, BindSampler, (GLuint unit, GLuint sampler))                                       \
    X(void, SamplerParameteri, (GLuint sampler, GLenum pname, GLint param))                   \
    X(void, GenFramebuffers, (GLsizei n, GLuint* framebuffers))                               \
    X(void, DeleteFramebuffers, (GLsizei n, const GLuint* framebuffers))                      \
    X(void, BindFramebuffer, (GLenum target, GLuint framebuffer))                             \
    X(void, FramebufferTexture2D, (GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level)) \
    X(GLenum, CheckFramebufferStatus, (GLenum target))                                        \
    X(void, GenRenderbuffers, (GLsizei n, GLuint* renderbuffers))                             \
    X(void, DeleteRenderbuffers, (GLsizei n, const GLuint* renderbuffers))                    \
    X(void, BindRenderbuffer, (GLenum target, GLuint renderbuffer))                           \
    X(void, RenderbufferStorage, (GLenum target, GLenum internalformat, GLsizei width, GLsizei height)) \
    X(void, FramebufferRenderbuffer, (GLenum target, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer)) \
    X(void, DrawBuffers, (GLsizei n, const GLenum* bufs))                                     \
    X(void, ReadPixels, (GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void* pixels)) \
    X(void, DrawArrays, (GLenum mode, GLint first, GLsizei count))                            \
    X(void, DrawElements, (GLenum mode, GLsizei count, GLenum type, const void* indices))      \
    X(void, DrawElementsInstanced, (GLenum mode, GLsizei count, GLenum type, const void* indices, GLsizei instancecount))

    // 注意：params 本身已带括号，这里不能再加一层
#define GE_GL_DECLARE_TYPE(ret, name, params) using PFN_##name = ret(GE_GL_APIENTRY*)params;
    GE_GL_FUNCTION_LIST(GE_GL_DECLARE_TYPE)
#undef GE_GL_DECLARE_TYPE

#define GE_GL_DECLARE_PTR(ret, name, params) extern PFN_##name name;
    GE_GL_FUNCTION_LIST(GE_GL_DECLARE_PTR)
#undef GE_GL_DECLARE_PTR

    // 加载全部函数；getProcAddress 通常是 glfwGetProcAddress
    bool Load(void* (*getProcAddress)(const char*));
    bool IsLoaded();
    // 已加载函数数量 / 清单总数
    std::size_t GetLoadedCount();
    std::size_t GetFunctionCount();
}
