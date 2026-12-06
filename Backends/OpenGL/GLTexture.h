#pragma once
// =============================================================================
// GLTexture：RHITexture 的 OpenGL 实现（glTexImage2D / glTexSubImage2D）
// =============================================================================
#include <cstdint>

#include "GamesEngine/RHI/RHITexture.h"

namespace ge::rhi
{
    class GLTexture final : public RHITexture
    {
    public:
        GLTexture(const TextureDesc& desc, const void* initialData);
        ~GLTexture() override;

        GLTexture(const GLTexture&) = delete;
        GLTexture& operator=(const GLTexture&) = delete;

        std::uint32_t GetWidth() const override { return m_Width; }
        std::uint32_t GetHeight() const override { return m_Height; }
        TextureFormat GetFormat() const override { return m_Format; }

        void Update(const void* data,
                    std::uint32_t width,
                    std::uint32_t height,
                    std::uint32_t offsetX = 0,
                    std::uint32_t offsetY = 0) override;

        unsigned int GetHandle() const { return m_Handle; }

    private:
        unsigned int m_Handle = 0;
        std::uint32_t m_Width = 0;
        std::uint32_t m_Height = 0;
        TextureFormat m_Format = TextureFormat::RGBA8;
    };
}
