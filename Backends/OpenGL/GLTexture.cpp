#include "GLTexture.h"

#include "GLLoader.h"
#include "GamesEngine/Core/Log.h"

namespace ge::rhi
{
    namespace
    {
        struct GLFormatInfo
        {
            unsigned int InternalFormat;
            unsigned int Format;
            unsigned int Type;
        };

        GLFormatInfo ToGLFormat(TextureFormat format)
        {
            switch (format)
            {
            case TextureFormat::RGBA8_SRGB:
                return {gl::GL_SRGB8_ALPHA8, gl::GL_RGBA, gl::GL_UNSIGNED_BYTE};
            case TextureFormat::RGBA16F:
                return {gl::GL_RGBA16F, gl::GL_RGBA, gl::GL_FLOAT};
            case TextureFormat::Depth24:
                return {gl::GL_DEPTH_COMPONENT24, gl::GL_DEPTH_COMPONENT, gl::GL_UNSIGNED_INT};
            case TextureFormat::RGBA8:
            default:
                return {gl::GL_RGBA8, gl::GL_RGBA, gl::GL_UNSIGNED_BYTE};
            }
        }
    }

    GLTexture::GLTexture(const TextureDesc& desc, const void* initialData)
        : m_Width(desc.Width), m_Height(desc.Height), m_Format(desc.Format)
    {
        if (m_Width == 0 || m_Height == 0)
        {
            GE_CORE_ERROR("GLTexture：尺寸非法 {0}x{1}", m_Width, m_Height);
            return;
        }

        const GLFormatInfo formatInfo = ToGLFormat(m_Format);

        gl::GenTextures(1, &m_Handle);
        gl::BindTexture(gl::GL_TEXTURE_2D, m_Handle);
        gl::PixelStorei(gl::GL_UNPACK_ALIGNMENT, 1);
        gl::TexImage2D(gl::GL_TEXTURE_2D,
                       0,
                       static_cast<gl::GLint>(formatInfo.InternalFormat),
                       static_cast<gl::GLsizei>(m_Width),
                       static_cast<gl::GLsizei>(m_Height),
                       0,
                       formatInfo.Format,
                       formatInfo.Type,
                       initialData);

        // 默认采样状态：不依赖 mipmap，保证纹理「完整」可采样。
        // 深度纹理只能用 NEAREST 过滤（无对比模式时线性过滤是未定义行为）。
        const bool isDepth = (m_Format == TextureFormat::Depth24);
        gl::TexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_MIN_FILTER,
                          static_cast<gl::GLint>(isDepth ? gl::GL_NEAREST : gl::GL_LINEAR));
        gl::TexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_MAG_FILTER,
                          static_cast<gl::GLint>(isDepth ? gl::GL_NEAREST : gl::GL_LINEAR));
        gl::TexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_WRAP_S, static_cast<gl::GLint>(gl::GL_CLAMP_TO_EDGE));
        gl::TexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_WRAP_T, static_cast<gl::GLint>(gl::GL_CLAMP_TO_EDGE));

        if (desc.GenerateMipmaps)
        {
            gl::GenerateMipmap(gl::GL_TEXTURE_2D);
        }

        gl::BindTexture(gl::GL_TEXTURE_2D, 0);

        GE_CORE_TRACE("GLTexture 创建：handle={0} {1}x{2} format={3}", m_Handle, m_Width, m_Height,
                      static_cast<int>(m_Format));
    }

    GLTexture::~GLTexture()
    {
        if (m_Handle != 0)
        {
            gl::DeleteTextures(1, &m_Handle);
            m_Handle = 0;
        }
    }

    void GLTexture::Update(const void* data,
                           std::uint32_t width,
                           std::uint32_t height,
                           std::uint32_t offsetX,
                           std::uint32_t offsetY)
    {
        if (m_Handle == 0 || data == nullptr || width == 0 || height == 0)
        {
            return;
        }

        if (offsetX + width > m_Width || offsetY + height > m_Height)
        {
            GE_CORE_ERROR("GLTexture::Update 越界：({0},{1}) {2}x{3} 超出 {4}x{5}",
                          offsetX, offsetY, width, height, m_Width, m_Height);
            return;
        }

        const GLFormatInfo formatInfo = ToGLFormat(m_Format);

        gl::BindTexture(gl::GL_TEXTURE_2D, m_Handle);
        gl::PixelStorei(gl::GL_UNPACK_ALIGNMENT, 1);
        gl::TexSubImage2D(gl::GL_TEXTURE_2D,
                          0,
                          static_cast<gl::GLint>(offsetX),
                          static_cast<gl::GLint>(offsetY),
                          static_cast<gl::GLsizei>(width),
                          static_cast<gl::GLsizei>(height),
                          formatInfo.Format,
                          formatInfo.Type,
                          data);
        gl::BindTexture(gl::GL_TEXTURE_2D, 0);
    }
}
