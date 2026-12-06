#include "GLBuffer.h"

#include "GLLoader.h"
#include "GamesEngine/Core/Log.h"

namespace ge::rhi
{
    namespace
    {
        unsigned int ToGLTarget(BufferUsage usage)
        {
            switch (usage)
            {
            case BufferUsage::Index: return gl::GL_ELEMENT_ARRAY_BUFFER;
            case BufferUsage::Uniform: return gl::GL_UNIFORM_BUFFER;
            case BufferUsage::Vertex:
            default: return gl::GL_ARRAY_BUFFER;
            }
        }
    }

    GLBuffer::GLBuffer(const BufferDesc& desc, const void* initialData)
        : m_Size(desc.Size), m_Usage(desc.Usage), m_Target(ToGLTarget(desc.Usage))
    {
        gl::GenBuffers(1, &m_Handle);
        gl::BindBuffer(m_Target, m_Handle);
        gl::BufferData(m_Target,
                       static_cast<gl::GLsizeiptr>(desc.Size),
                       initialData,
                       desc.Dynamic ? gl::GL_DYNAMIC_DRAW : gl::GL_STATIC_DRAW);
        gl::BindBuffer(m_Target, 0);

        GE_CORE_TRACE("GLBuffer 创建：handle={0} size={1} usage={2} dynamic={3}",
                      m_Handle, desc.Size, static_cast<int>(desc.Usage), desc.Dynamic);
    }

    GLBuffer::~GLBuffer()
    {
        if (m_Handle != 0)
        {
            gl::DeleteBuffers(1, &m_Handle);
            m_Handle = 0;
        }
    }

    void GLBuffer::Update(const void* data, std::uint64_t size, std::uint64_t offset)
    {
        if (m_Handle == 0 || data == nullptr || size == 0)
        {
            return;
        }
        if (offset + size > m_Size)
        {
            GE_CORE_ERROR("GLBuffer::Update 越界：offset {0} + size {1} > capacity {2}", offset, size, m_Size);
            return;
        }

        gl::BindBuffer(m_Target, m_Handle);
        gl::BufferSubData(m_Target,
                          static_cast<gl::GLintptr>(offset),
                          static_cast<gl::GLsizeiptr>(size),
                          data);
        gl::BindBuffer(m_Target, 0);
    }
}
