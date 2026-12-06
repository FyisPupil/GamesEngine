#pragma once
// =============================================================================
// RHIBuffer：顶点 / 索引 / Uniform 缓冲的统一抽象
// =============================================================================
#include <cstdint>

#include "GamesEngine/RHI/Types.h"

namespace ge::rhi
{
    class RHIBuffer
    {
    public:
        virtual ~RHIBuffer() = default;

        virtual std::uint64_t GetSize() const = 0;
        virtual BufferUsage GetUsage() const = 0;

        // 更新缓冲内容；offset + size 不能超过创建时的大小
        virtual void Update(const void* data, std::uint64_t size, std::uint64_t offset = 0) = 0;
    };
}
