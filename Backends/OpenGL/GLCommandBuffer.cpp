#include "GLCommandBuffer.h"

#include <glm/gtc/type_ptr.hpp>

#include "GLBuffer.h"
#include "GLFramebuffer.h"
#include "GLLoader.h"
#include "GLPipeline.h"
#include "GLSampler.h"
#include "GLTexture.h"
#include "GamesEngine/Core/Log.h"

namespace ge::rhi
{
    void GLCommandBuffer::Begin()
    {
        m_Pipeline = nullptr;
        m_VertexBuffer = nullptr;
        m_IndexBuffer = nullptr;
        m_InstanceBuffer = nullptr;
        m_InstanceOffset = 0;
        m_Target = nullptr;
        m_InRenderPass = false;
    }

    void GLCommandBuffer::End()
    {
        if (m_InRenderPass)
        {
            EndRenderPass();
        }
    }

    void GLCommandBuffer::BeginRenderPass(const RenderPassDesc& desc)
    {
        m_Target = dynamic_cast<GLFramebuffer*>(desc.Target);
        gl::BindFramebuffer(gl::GL_FRAMEBUFFER, m_Target != nullptr ? m_Target->GetHandle() : 0);

        Viewport viewport = desc.ViewportSize;
        if ((viewport.Width == 0 || viewport.Height == 0) && m_Target != nullptr)
        {
            // 离屏目标：没给 viewport 就铺满整个渲染目标
            viewport = {0, 0, m_Target->GetWidth(), m_Target->GetHeight()};
        }

        if (viewport.Width != 0 && viewport.Height != 0)
        {
            gl::Viewport(static_cast<gl::GLint>(viewport.X),
                         static_cast<gl::GLint>(viewport.Y),
                         static_cast<gl::GLsizei>(viewport.Width),
                         static_cast<gl::GLsizei>(viewport.Height));
        }

        gl::GLbitfield clearMask = 0;
        if (desc.ClearColorEnabled)
        {
            gl::ClearColor(desc.ClearColor.r, desc.ClearColor.g, desc.ClearColor.b, desc.ClearColor.a);
            clearMask |= gl::GL_COLOR_BUFFER_BIT;
        }
        if (desc.ClearDepthEnabled)
        {
            clearMask |= gl::GL_DEPTH_BUFFER_BIT;
        }
        if (clearMask != 0)
        {
            gl::Clear(clearMask);
        }

        m_InRenderPass = true;
    }

    void GLCommandBuffer::EndRenderPass()
    {
        if (m_Target != nullptr)
        {
            gl::BindFramebuffer(gl::GL_FRAMEBUFFER, 0);
            m_Target = nullptr;
        }
        m_InRenderPass = false;
    }

    void GLCommandBuffer::SetPipeline(RHIPipeline* pipeline)
    {
        m_Pipeline = dynamic_cast<GLPipeline*>(pipeline);
        if (m_Pipeline == nullptr)
        {
            GE_CORE_ERROR("GLCommandBuffer：传入的管线不是 OpenGL 管线");
            return;
        }

        m_Pipeline->Apply();

        // 如果顶点缓冲已经绑定过，重新写一遍属性（保证顺序无关）
        if (m_VertexBuffer != nullptr)
        {
            m_Pipeline->SetupVertexAttributes(*m_VertexBuffer, m_InstanceBuffer, m_InstanceOffset);
        }
    }

    void GLCommandBuffer::BindVertexBuffer(RHIBuffer* buffer, std::uint32_t offset)
    {
        m_VertexBuffer = dynamic_cast<GLBuffer*>(buffer);
        if (m_VertexBuffer == nullptr)
        {
            GE_CORE_ERROR("GLCommandBuffer：传入的缓冲不是 OpenGL 缓冲");
            return;
        }

        if (offset != 0)
        {
            GE_CORE_WARN("GLCommandBuffer：暂不支持顶点缓冲 offset（收到 {0}），已忽略", offset);
        }

        if (m_Pipeline != nullptr)
        {
            m_Pipeline->SetupVertexAttributes(*m_VertexBuffer, m_InstanceBuffer, m_InstanceOffset);
        }
    }

    void GLCommandBuffer::BindInstanceBuffer(RHIBuffer* buffer, std::uint32_t offsetBytes)
    {
        m_InstanceBuffer = dynamic_cast<GLBuffer*>(buffer);
        if (m_InstanceBuffer == nullptr)
        {
            GE_CORE_ERROR("GLCommandBuffer：传入的实例缓冲不是 OpenGL 缓冲");
            return;
        }

        m_InstanceOffset = offsetBytes;

        if (m_Pipeline != nullptr && m_VertexBuffer != nullptr)
        {
            m_Pipeline->SetupVertexAttributes(*m_VertexBuffer, m_InstanceBuffer, m_InstanceOffset);
        }
    }

    void GLCommandBuffer::BindIndexBuffer(RHIBuffer* buffer, IndexFormat format)
    {
        m_IndexBuffer = dynamic_cast<GLBuffer*>(buffer);
        if (m_IndexBuffer == nullptr)
        {
            GE_CORE_ERROR("GLCommandBuffer：传入的索引缓冲不是 OpenGL 缓冲");
            return;
        }

        m_IndexType = (format == IndexFormat::UInt16) ? gl::GL_UNSIGNED_SHORT : gl::GL_UNSIGNED_INT;

        if (m_Pipeline != nullptr)
        {
            m_Pipeline->BindIndexBuffer(*m_IndexBuffer);
        }
    }

    void GLCommandBuffer::BindTexture(std::uint32_t slot, RHITexture* texture)
    {
        auto* glTexture = dynamic_cast<GLTexture*>(texture);
        if (glTexture == nullptr)
        {
            GE_CORE_ERROR("GLCommandBuffer：传入的纹理不是 OpenGL 纹理");
            return;
        }

        gl::ActiveTexture(static_cast<gl::GLenum>(gl::GL_TEXTURE0 + slot));
        gl::BindTexture(gl::GL_TEXTURE_2D, glTexture->GetHandle());
        gl::ActiveTexture(gl::GL_TEXTURE0);
    }

    void GLCommandBuffer::BindSampler(std::uint32_t slot, RHISampler* sampler)
    {
        auto* glSampler = dynamic_cast<GLSampler*>(sampler);
        if (glSampler == nullptr)
        {
            GE_CORE_ERROR("GLCommandBuffer：传入的采样器不是 OpenGL 采样器");
            return;
        }
        gl::BindSampler(slot, glSampler->GetHandle());
    }

    int GLCommandBuffer::ResolveUniformLocation(const char* name) const
    {
        if (m_Pipeline == nullptr)
        {
            GE_CORE_WARN("GLCommandBuffer：SetUniform 之前必须先 SetPipeline（uniform={0}）", name);
            return -1;
        }
        return m_Pipeline->GetUniformLocation(name);
    }

    void GLCommandBuffer::SetUniform(const char* name, float value)
    {
        const int location = ResolveUniformLocation(name);
        if (location >= 0)
        {
            gl::Uniform1f(location, value);
        }
    }

    void GLCommandBuffer::SetUniform(const char* name, int value)
    {
        const int location = ResolveUniformLocation(name);
        if (location >= 0)
        {
            gl::Uniform1i(location, value);
        }
    }

    void GLCommandBuffer::SetUniform(const char* name, const glm::vec2& value)
    {
        const int location = ResolveUniformLocation(name);
        if (location >= 0)
        {
            gl::Uniform2f(location, value.x, value.y);
        }
    }

    void GLCommandBuffer::SetUniform(const char* name, const glm::vec3& value)
    {
        const int location = ResolveUniformLocation(name);
        if (location >= 0)
        {
            gl::Uniform3f(location, value.x, value.y, value.z);
        }
    }

    void GLCommandBuffer::SetUniform(const char* name, const glm::vec4& value)
    {
        const int location = ResolveUniformLocation(name);
        if (location >= 0)
        {
            gl::Uniform4f(location, value.x, value.y, value.z, value.w);
        }
    }

    void GLCommandBuffer::SetUniform(const char* name, const glm::mat4& value)
    {
        const int location = ResolveUniformLocation(name);
        if (location >= 0)
        {
            // GLSL 是列主序，glm 也是列主序 -> transpose = GL_FALSE
            gl::UniformMatrix4fv(location, 1, gl::GL_FALSE, glm::value_ptr(value));
        }
    }

    int GLCommandBuffer::ResolveUniformArrayLocation(const char* name) const
    {
        if (m_Pipeline == nullptr)
        {
            GE_CORE_WARN("GLCommandBuffer：SetUniformArray 之前必须先 SetPipeline（uniform={0}）", name);
            return -1;
        }

        int location = m_Pipeline->GetUniformLocation(name);
        if (location >= 0)
        {
            return location;
        }

        // 部分驱动只认 "name[0]" 形式
        const std::string indexed = std::string(name) + "[0]";
        return m_Pipeline->GetUniformLocation(indexed.c_str());
    }

    void GLCommandBuffer::SetUniformArray(const char* name, const float* values, std::uint32_t count)
    {
        const int location = ResolveUniformArrayLocation(name);
        if (location >= 0 && values != nullptr && count > 0)
        {
            gl::Uniform1fv(location, static_cast<gl::GLsizei>(count), values);
        }
    }

    void GLCommandBuffer::SetUniformArray(const char* name, const int* values, std::uint32_t count)
    {
        const int location = ResolveUniformArrayLocation(name);
        if (location >= 0 && values != nullptr && count > 0)
        {
            gl::Uniform1iv(location, static_cast<gl::GLsizei>(count), values);
        }
    }

    void GLCommandBuffer::SetUniformArray(const char* name, const glm::vec3* values, std::uint32_t count)
    {
        const int location = ResolveUniformArrayLocation(name);
        if (location >= 0 && values != nullptr && count > 0)
        {
            gl::Uniform3fv(location, static_cast<gl::GLsizei>(count), glm::value_ptr(values[0]));
        }
    }

    void GLCommandBuffer::Draw(std::uint32_t vertexCount, std::uint32_t firstVertex)
    {
        if (!m_InRenderPass || m_Pipeline == nullptr || m_VertexBuffer == nullptr || vertexCount == 0)
        {
            return;
        }

        m_Pipeline->SetupVertexAttributes(*m_VertexBuffer, m_InstanceBuffer, m_InstanceOffset);
        gl::DrawArrays(m_Pipeline->GetPrimitiveMode(),
                       static_cast<gl::GLint>(firstVertex),
                       static_cast<gl::GLsizei>(vertexCount));
    }

    void GLCommandBuffer::DrawIndexed(std::uint32_t indexCount, std::uint32_t firstIndex)
    {
        if (!m_InRenderPass || m_Pipeline == nullptr || m_VertexBuffer == nullptr || m_IndexBuffer == nullptr ||
            indexCount == 0)
        {
            return;
        }

        m_Pipeline->SetupVertexAttributes(*m_VertexBuffer, m_InstanceBuffer, m_InstanceOffset);
        m_Pipeline->BindIndexBuffer(*m_IndexBuffer);
        gl::DrawElements(m_Pipeline->GetPrimitiveMode(),
                         static_cast<gl::GLsizei>(indexCount),
                         m_IndexType,
                         reinterpret_cast<const void*>(static_cast<std::uintptr_t>(firstIndex) *
                                                       (m_IndexType == gl::GL_UNSIGNED_SHORT ? 2u : 4u)));
    }

    void GLCommandBuffer::DrawIndexedInstanced(std::uint32_t instanceCount,
                                               std::uint32_t indexCount,
                                               std::uint32_t firstIndex)
    {
        if (!m_InRenderPass || m_Pipeline == nullptr || m_VertexBuffer == nullptr || m_IndexBuffer == nullptr ||
            indexCount == 0 || instanceCount == 0)
        {
            return;
        }

        m_Pipeline->SetupVertexAttributes(*m_VertexBuffer, m_InstanceBuffer, m_InstanceOffset);
        m_Pipeline->BindIndexBuffer(*m_IndexBuffer);
        gl::DrawElementsInstanced(m_Pipeline->GetPrimitiveMode(),
                                  static_cast<gl::GLsizei>(indexCount),
                                  m_IndexType,
                                  reinterpret_cast<const void*>(static_cast<std::uintptr_t>(firstIndex) *
                                                                (m_IndexType == gl::GL_UNSIGNED_SHORT ? 2u : 4u)),
                                  static_cast<gl::GLsizei>(instanceCount));
    }
}
