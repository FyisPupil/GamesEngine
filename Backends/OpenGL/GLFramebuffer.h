#pragma once
// =============================================================================
// GLFramebuffer：RHIFramebuffer 的 OpenGL 实现
// 颜色附件是一张 GLTexture（可作为纹理被采样），深度用 renderbuffer。
// =============================================================================
#include <cstdint>
#include <memory>

#include "GamesEngine/RHI/RHIFramebuffer.h"

namespace ge::rhi
{
    class GLTexture;

    class GLFramebuffer final : public RHIFramebuffer
    {
    public:
        explicit GLFramebuffer(const FramebufferDesc& desc);
        ~GLFramebuffer() override;

        GLFramebuffer(const GLFramebuffer&) = delete;
        GLFramebuffer& operator=(const GLFramebuffer&) = delete;

        std::uint32_t GetWidth() const override { return m_Width; }
        std::uint32_t GetHeight() const override { return m_Height; }
        bool IsValid() const override { return m_Valid; }

        RHITexture* GetColorAttachment() override;
        RHITexture* GetDepthAttachment() override;

        unsigned int GetHandle() const { return m_Handle; }

        void Bind() const;
        static void Unbind();

    private:
        unsigned int m_Handle = 0;
        unsigned int m_DepthRenderbuffer = 0;
        std::unique_ptr<GLTexture> m_Color;
        std::unique_ptr<GLTexture> m_DepthTexture;
        std::uint32_t m_Width = 0;
        std::uint32_t m_Height = 0;
        bool m_Valid = false;
    };
}
