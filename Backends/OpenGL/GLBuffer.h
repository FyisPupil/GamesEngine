#pragma once
// =============================================================================
// GLBuffer：RHIBuffer 的 OpenGL 实现
// =============================================================================
#include <cstdint>

#include "GamesEngine/RHI/RHIBuffer.h"

namespace ge::rhi
{
    class GLBuffer final : public RHIBuffer
    {
    public:
        GLBuffer(const BufferDesc& desc, const void* initialData);
        ~GLBuffer() override;

        GLBuffer(const GLBuffer&) = delete;
        GLBuffer& operator=(const GLBuffer&) = delete;

        std::uint64_t GetSize() const override { return m_Size; }
        BufferUsage GetUsage() const override { return m_Usage; }

        void Update(const void* data, std::uint64_t size, std::uint64_t offset) override;

        unsigned int GetHandle() const { return m_Handle; }
        unsigned int GetTarget() const { return m_Target; }

    private:
        unsigned int m_Handle = 0;
        unsigned int m_Target = 0;
        std::uint64_t m_Size = 0;
        BufferUsage m_Usage = BufferUsage::Vertex;
    };
}
