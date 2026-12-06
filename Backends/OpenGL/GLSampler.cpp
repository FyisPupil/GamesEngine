#include "GLSampler.h"

#include "GLLoader.h"
#include "GamesEngine/Core/Log.h"

namespace ge::rhi
{
    namespace
    {
        unsigned int ToGLMinFilter(FilterMode mode, bool useMipmaps)
        {
            if (useMipmaps)
            {
                return mode == FilterMode::Nearest ? gl::GL_NEAREST : gl::GL_LINEAR_MIPMAP_LINEAR;
            }
            return mode == FilterMode::Nearest ? gl::GL_NEAREST : gl::GL_LINEAR;
        }

        unsigned int ToGLMagFilter(FilterMode mode)
        {
            return mode == FilterMode::Nearest ? gl::GL_NEAREST : gl::GL_LINEAR;
        }

        unsigned int ToGLWrap(WrapMode mode)
        {
            switch (mode)
            {
            case WrapMode::ClampToEdge: return gl::GL_CLAMP_TO_EDGE;
            case WrapMode::MirroredRepeat: return gl::GL_MIRRORED_REPEAT;
            case WrapMode::Repeat:
            default: return gl::GL_REPEAT;
            }
        }
    }

    GLSampler::GLSampler(const SamplerDesc& desc) : m_Desc(desc)
    {
        gl::GenSamplers(1, &m_Handle);
        if (m_Handle == 0)
        {
            GE_CORE_ERROR("GLSampler：创建失败");
            return;
        }

        gl::SamplerParameteri(m_Handle, gl::GL_TEXTURE_MIN_FILTER,
                              static_cast<gl::GLint>(ToGLMinFilter(desc.MinFilter, desc.UseMipmaps)));
        gl::SamplerParameteri(m_Handle, gl::GL_TEXTURE_MAG_FILTER,
                              static_cast<gl::GLint>(ToGLMagFilter(desc.MagFilter)));
        gl::SamplerParameteri(m_Handle, gl::GL_TEXTURE_WRAP_S, static_cast<gl::GLint>(ToGLWrap(desc.WrapU)));
        gl::SamplerParameteri(m_Handle, gl::GL_TEXTURE_WRAP_T, static_cast<gl::GLint>(ToGLWrap(desc.WrapV)));
    }

    GLSampler::~GLSampler()
    {
        if (m_Handle != 0)
        {
            gl::DeleteSamplers(1, &m_Handle);
            m_Handle = 0;
        }
    }
}
