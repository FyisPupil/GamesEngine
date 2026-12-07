#include "GLPipeline.h"

#include "GLBuffer.h"
#include "GLLoader.h"
#include "GLShader.h"
#include "GamesEngine/Core/Log.h"

namespace ge::rhi
{
    GLPipeline::GLPipeline(const PipelineDesc& desc) : m_Desc(desc)
    {
        const GLShader* shader = dynamic_cast<const GLShader*>(m_Desc.Shader.get());
        if (shader == nullptr || !shader->IsValid())
        {
            GE_CORE_ERROR("GLPipeline：着色器无效，管线创建失败");
            return;
        }

        gl::GenVertexArrays(1, &m_VAO);
        if (m_VAO == 0)
        {
            GE_CORE_ERROR("GLPipeline：VAO 创建失败");
            return;
        }

        m_Program = shader->GetProgram();
        m_Valid = true;
        GE_CORE_TRACE("GLPipeline 创建：program={0} vao={1} 属性数={2}",
                      shader->GetProgram(), m_VAO, m_Desc.Layout.Attributes.size());
    }

    int GLPipeline::GetUniformLocation(const char* name) const
    {
        if (name == nullptr || m_Program == 0)
        {
            return -1;
        }

        const auto cached = m_UniformCache.find(name);
        if (cached != m_UniformCache.end())
        {
            return cached->second;
        }

        const int location = static_cast<int>(gl::GetUniformLocation(m_Program, name));
        m_UniformCache.emplace(name, location);

        if (location < 0)
        {
            GE_CORE_WARN("着色器里的 uniform 不存在（可能是编译器优化掉了）：{0}", name);
        }
        return location;
    }

    GLPipeline::~GLPipeline()
    {
        if (m_VAO != 0)
        {
            gl::DeleteVertexArrays(1, &m_VAO);
            m_VAO = 0;
        }
    }

    unsigned int GLPipeline::GetPrimitiveMode() const
    {
        switch (m_Desc.Topology)
        {
        case PrimitiveTopology::LineList: return gl::GL_LINES;
        case PrimitiveTopology::PointList: return gl::GL_POINTS;
        case PrimitiveTopology::TriangleStrip: return gl::GL_TRIANGLE_STRIP;
        case PrimitiveTopology::TriangleList:
        default: return gl::GL_TRIANGLES;
        }
    }

    void GLPipeline::Apply() const
    {
        const GLShader* shader = dynamic_cast<const GLShader*>(m_Desc.Shader.get());
        if (shader == nullptr || !shader->IsValid())
        {
            return;
        }

        gl::UseProgram(shader->GetProgram());

        if (m_Desc.DepthTest)
        {
            gl::Enable(gl::GL_DEPTH_TEST);
            gl::DepthFunc(gl::GL_LEQUAL);
        }
        else
        {
            gl::Disable(gl::GL_DEPTH_TEST);
        }
        gl::DepthMask(m_Desc.DepthWrite ? gl::GL_TRUE : gl::GL_FALSE);

        if (m_Desc.Blend == BlendMode::AlphaBlend)
        {
            gl::Enable(gl::GL_BLEND);
            gl::BlendFunc(gl::GL_SRC_ALPHA, gl::GL_ONE_MINUS_SRC_ALPHA);
        }
        else
        {
            gl::Disable(gl::GL_BLEND);
        }

        if (m_Desc.Cull == CullMode::None)
        {
            gl::Disable(gl::GL_CULL_FACE);
        }
        else
        {
            gl::Enable(gl::GL_CULL_FACE);
            gl::CullFace(m_Desc.Cull == CullMode::Back ? gl::GL_BACK : gl::GL_FRONT);
            gl::FrontFace(gl::GL_CCW);
        }
    }

    void GLPipeline::SetupVertexAttributes(const GLBuffer& vertexBuffer,
                                           const GLBuffer* instanceBuffer,
                                           std::uint32_t instanceOffsetBytes) const
    {
        if (m_VAO == 0)
        {
            return;
        }

        gl::BindVertexArray(m_VAO);

        // ---- 逐顶点流 ----
        gl::BindBuffer(gl::GL_ARRAY_BUFFER, vertexBuffer.GetHandle());
        for (const VertexAttribute& attribute : m_Desc.Layout.Attributes)
        {
            if (attribute.PerInstance)
            {
                continue;
            }

            gl::EnableVertexAttribArray(attribute.Location);
            gl::VertexAttribPointer(attribute.Location,
                                    static_cast<gl::GLint>(attribute.Components),
                                    gl::GL_FLOAT,
                                    attribute.Normalized ? gl::GL_TRUE : gl::GL_FALSE,
                                    static_cast<gl::GLsizei>(m_Desc.Layout.Stride),
                                    reinterpret_cast<const void*>(static_cast<std::uintptr_t>(attribute.Offset)));
            gl::VertexAttribDivisor(attribute.Location, 0);
        }

        // ---- 每实例流 ----
        const unsigned int instanceHandle = instanceBuffer != nullptr ? instanceBuffer->GetHandle() : 0;
        gl::BindBuffer(gl::GL_ARRAY_BUFFER, instanceHandle);

        for (const VertexAttribute& attribute : m_Desc.Layout.Attributes)
        {
            if (!attribute.PerInstance)
            {
                continue;
            }

            if (instanceHandle == 0)
            {
                gl::DisableVertexAttribArray(attribute.Location);
                continue;
            }

            gl::EnableVertexAttribArray(attribute.Location);
            gl::VertexAttribPointer(
                attribute.Location,
                static_cast<gl::GLint>(attribute.Components),
                gl::GL_FLOAT,
                attribute.Normalized ? gl::GL_TRUE : gl::GL_FALSE,
                static_cast<gl::GLsizei>(m_Desc.Layout.InstanceStride),
                reinterpret_cast<const void*>(static_cast<std::uintptr_t>(attribute.Offset + instanceOffsetBytes)));
            gl::VertexAttribDivisor(attribute.Location, 1);
        }

        gl::BindBuffer(gl::GL_ARRAY_BUFFER, 0);
    }

    void GLPipeline::BindIndexBuffer(const GLBuffer& indexBuffer) const
    {
        if (m_VAO == 0)
        {
            return;
        }
        gl::BindVertexArray(m_VAO);
        gl::BindBuffer(gl::GL_ELEMENT_ARRAY_BUFFER, indexBuffer.GetHandle());
    }
}
