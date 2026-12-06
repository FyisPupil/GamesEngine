#include "GLCommandBuffer.h"

#include "GLBuffer.h"
#include "GLLoader.h"
#include "GLPipeline.h"
#include "GamesEngine/Core/Log.h"

namespace ge::rhi
{
    void GLCommandBuffer::Begin()
    {
        m_Pipeline = nullptr;
        m_VertexBuffer = nullptr;
        m_IndexBuffer = nullptr;
        m_InRenderPass = false;
    }

    void GLCommandBuffer::End()
    {
        m_InRenderPass = false;
    }

    void GLCommandBuffer::BeginRenderPass(const RenderPassDesc& desc)
    {
        const Viewport& viewport = desc.ViewportSize;
        gl::Viewport(static_cast<gl::GLint>(viewport.X),
                     static_cast<gl::GLint>(viewport.Y),
                     static_cast<gl::GLsizei>(viewport.Width),
                     static_cast<gl::GLsizei>(viewport.Height));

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

        // 如果顶点缓冲已经绑定过，重新写一遍属性（顺序无关）
        if (m_VertexBuffer != nullptr)
        {
            m_Pipeline->SetupVertexAttributes(*m_VertexBuffer);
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
            m_Pipeline->SetupVertexAttributes(*m_VertexBuffer);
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

    void GLCommandBuffer::Draw(std::uint32_t vertexCount, std::uint32_t firstVertex)
    {
        if (!m_InRenderPass || m_Pipeline == nullptr || m_VertexBuffer == nullptr || vertexCount == 0)
        {
            return;
        }

        gl::BindVertexArray(0); // 保证 VAO 是管线自己的（SetupVertexAttributes 已绑定）
        m_Pipeline->SetupVertexAttributes(*m_VertexBuffer);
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

        m_Pipeline->SetupVertexAttributes(*m_VertexBuffer);
        m_Pipeline->BindIndexBuffer(*m_IndexBuffer);
        gl::DrawElements(m_Pipeline->GetPrimitiveMode(),
                         static_cast<gl::GLsizei>(indexCount),
                         m_IndexType,
                         reinterpret_cast<const void*>(static_cast<std::uintptr_t>(firstIndex) *
                                                       (m_IndexType == gl::GL_UNSIGNED_SHORT ? 2u : 4u)));
    }
}
