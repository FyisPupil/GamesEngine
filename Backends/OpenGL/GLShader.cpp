#include "GLShader.h"

#include <vector>

#include "GLLoader.h"
#include "GamesEngine/Core/Log.h"

namespace ge::rhi
{
    GLShader::GLShader(const ShaderDesc& desc) : m_DebugName(desc.DebugName)
    {
        if (gl::CreateProgram == nullptr)
        {
            GE_CORE_ERROR("GLShader：OpenGL 函数未加载，无法创建着色器");
            return;
        }

        m_Program = gl::CreateProgram();

        const unsigned int vertexStage = CompileStage(gl::GL_VERTEX_SHADER, desc.VertexSource, "vertex");
        const unsigned int fragmentStage = CompileStage(gl::GL_FRAGMENT_SHADER, desc.FragmentSource, "fragment");

        if (vertexStage != 0 && fragmentStage != 0)
        {
            gl::AttachShader(m_Program, vertexStage);
            gl::AttachShader(m_Program, fragmentStage);
            gl::LinkProgram(m_Program);

            gl::GLint linked = 0;
            gl::GetProgramiv(m_Program, gl::GL_LINK_STATUS, &linked);
            if (linked == 0)
            {
                gl::GLint logLength = 0;
                gl::GetProgramiv(m_Program, gl::GL_INFO_LOG_LENGTH, &logLength);
                std::vector<char> infoLog(static_cast<std::size_t>(logLength > 1 ? logLength : 1), '\0');
                gl::GetProgramInfoLog(m_Program, static_cast<gl::GLsizei>(infoLog.size()), nullptr, infoLog.data());
                GE_CORE_ERROR("着色器链接失败 [{0}]：{1}", m_DebugName, infoLog.data());
            }
            else
            {
                m_Valid = true;
            }
        }

        if (vertexStage != 0)
        {
            gl::DeleteShader(vertexStage);
        }
        if (fragmentStage != 0)
        {
            gl::DeleteShader(fragmentStage);
        }

        if (m_Valid)
        {
            GE_CORE_INFO("着色器编译成功：{0}", m_DebugName.empty() ? "(unnamed)" : m_DebugName);
        }
    }

    GLShader::~GLShader()
    {
        if (m_Program != 0)
        {
            gl::DeleteProgram(m_Program);
            m_Program = 0;
        }
    }

    unsigned int GLShader::CompileStage(unsigned int stage, const std::string& source, const char* stageName)
    {
        if (source.empty())
        {
            GE_CORE_ERROR("着色器 [{0}] 的 {1} 阶段源码为空", m_DebugName, stageName);
            return 0;
        }

        const unsigned int handle = gl::CreateShader(stage);
        const char* sourcePtr = source.c_str();
        gl::ShaderSource(handle, 1, &sourcePtr, nullptr);
        gl::CompileShader(handle);

        gl::GLint compiled = 0;
        gl::GetShaderiv(handle, gl::GL_COMPILE_STATUS, &compiled);
        if (compiled == 0)
        {
            gl::GLint logLength = 0;
            gl::GetShaderiv(handle, gl::GL_INFO_LOG_LENGTH, &logLength);
            std::vector<char> infoLog(static_cast<std::size_t>(logLength > 1 ? logLength : 1), '\0');
            gl::GetShaderInfoLog(handle, static_cast<gl::GLsizei>(infoLog.size()), nullptr, infoLog.data());
            GE_CORE_ERROR("着色器编译失败 [{0}] 的 {1} 阶段：{2}", m_DebugName, stageName, infoLog.data());
            gl::DeleteShader(handle);
            return 0;
        }

        return handle;
    }
}
