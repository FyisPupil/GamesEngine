#include "GamesEngine/Core/Memory/LinearAllocator.h"

#include <algorithm>

namespace ge
{
    namespace
    {
        constexpr std::size_t kBaseAlignment = 64;
    }

    LinearAllocator::LinearAllocator(std::size_t capacity) : m_Capacity(capacity)
    {
        if (m_Capacity > 0)
        {
            m_Data = static_cast<std::uint8_t*>(::operator new(m_Capacity, std::align_val_t(kBaseAlignment)));
        }
    }

    LinearAllocator::~LinearAllocator()
    {
        if (m_Data != nullptr)
        {
            ::operator delete(m_Data, std::align_val_t(kBaseAlignment));
            m_Data = nullptr;
        }
        m_Capacity = 0;
        m_Offset = 0;
    }

    void* LinearAllocator::Allocate(std::size_t size, std::size_t alignment)
    {
        if (m_Data == nullptr || size == 0)
        {
            return nullptr;
        }

        // 对齐必须是 2 的幂
        if (alignment == 0)
        {
            alignment = 1;
        }
        if ((alignment & (alignment - 1)) != 0)
        {
            return nullptr;
        }

        const std::size_t aligned = (m_Offset + (alignment - 1)) & ~(alignment - 1);
        if (aligned > m_Capacity || size > m_Capacity - aligned)
        {
            return nullptr;
        }

        void* result = m_Data + aligned;
        m_Offset = aligned + size;
        return result;
    }

    void LinearAllocator::Reset()
    {
        m_Offset = 0;
    }

    float LinearAllocator::GetUsageRatio() const
    {
        if (m_Capacity == 0)
        {
            return 0.0f;
        }
        return static_cast<float>(m_Offset) / static_cast<float>(m_Capacity);
    }
}
