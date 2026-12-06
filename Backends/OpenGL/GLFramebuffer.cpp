#include "GLFramebuffer.h"

#include "GLLoader.h"
#include "GLTexture.h"
#include "GamesEngine/Core/Log.h"

namespace ge::rhi
{
    GLFramebuffer::GLFramebuffer(const FramebufferDesc& desc) : m_Width(desc.Width), m_Height(desc.Height)
    {
        if (m_Width == 0 || m_Height == 0)
        {
            GE_CORE_ERROR("GLFramebuffer：尺寸非法 {0}x{1}", m_Width, m_Height);
            return;
        }

        gl::GenFramebuffers(1, &m_Handle);
        gl::BindFramebuffer(gl::GL_FRAMEBUFFER, m_Handle);

        if (desc.HasColor)
        {
            TextureDesc textureDesc;
            textureDesc.Width = m_Width;
            textureDesc.Height = m_Height;
            textureDesc.Format = desc.ColorFormat;
            textureDesc.GenerateMipmaps = false;
            textureDesc.DebugName = desc.DebugName;

            m_Color = std::make_unique<GLTexture>(textureDesc, nullptr);
            gl::FramebufferTexture2D(gl::GL_FRAMEBUFFER,
                                     gl::GL_COLOR_ATTACHMENT0,
                                     gl::GL_TEXTURE_2D,
                                     m_Color->GetHandle(),
                                     0);
        }

        if (desc.HasDepth)
        {
            gl::GenRenderbuffers(1, &m_DepthRenderbuffer);
            gl::BindRenderbuffer(gl::GL_RENDERBUFFER, m_DepthRenderbuffer);
            gl::RenderbufferStorage(gl::GL_RENDERBUFFER,
                                    gl::GL_DEPTH_COMPONENT24,
                                    static_cast<gl::GLsizei>(m_Width),
                                    static_cast<gl::GLsizei>(m_Height));
            gl::FramebufferRenderbuffer(gl::GL_FRAMEBUFFER,
                                        gl::GL_DEPTH_ATTACHMENT,
                                        gl::GL_RENDERBUFFER,
                                        m_DepthRenderbuffer);
            gl::BindRenderbuffer(gl::GL_RENDERBUFFER, 0);
        }

        const unsigned int status = gl::CheckFramebufferStatus(gl::GL_FRAMEBUFFER);
        m_Valid = (status == gl::GL_FRAMEBUFFER_COMPLETE);

        gl::BindFramebuffer(gl::GL_FRAMEBUFFER, 0);

        if (m_Valid)
        {
            GE_CORE_INFO("GLFramebuffer 创建：{0}x{1} handle={2} 颜色={3} 深度={4}", m_Width, m_Height, m_Handle,
                         desc.HasColor ? "是" : "否", desc.HasDepth ? "是" : "否");
        }
        else
        {
            GE_CORE_ERROR("GLFramebuffer 不完整：status=0x{0:x}", status);
        }
    }

    GLFramebuffer::~GLFramebuffer()
    {
        // 先释放附件再删 FBO
        m_Color.reset();
        if (m_DepthRenderbuffer != 0)
        {
            gl::DeleteRenderbuffers(1, &m_DepthRenderbuffer);
            m_DepthRenderbuffer = 0;
        }
        if (m_Handle != 0)
        {
            gl::DeleteFramebuffers(1, &m_Handle);
            m_Handle = 0;
        }
    }

    RHITexture* GLFramebuffer::GetColorAttachment()
    {
        return m_Color.get();
    }

    void GLFramebuffer::Bind() const
    {
        gl::BindFramebuffer(gl::GL_FRAMEBUFFER, m_Handle);
    }

    void GLFramebuffer::Unbind()
    {
        gl::BindFramebuffer(gl::GL_FRAMEBUFFER, 0);
    }
}
