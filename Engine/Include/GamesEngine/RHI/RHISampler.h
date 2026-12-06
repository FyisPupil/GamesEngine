#pragma once
// =============================================================================
// RHISampler：采样状态（过滤 + 寻址），与纹理分离
// =============================================================================
#include "GamesEngine/RHI/Types.h"

namespace ge::rhi
{
    class RHISampler
    {
    public:
        virtual ~RHISampler() = default;

        virtual const SamplerDesc& GetDesc() const = 0;
    };
}
