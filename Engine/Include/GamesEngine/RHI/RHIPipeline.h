#pragma once
// =============================================================================
// RHIPipeline：着色器 + 顶点布局 + 固定功能状态（深度/剔除/混合/拓扑）
//
// 对应 OpenGL 的「program + VAO + glState」组合，对应 Vulkan 的
// VkPipeline（图形管线状态对象）。渲染器只认这个接口。
// =============================================================================
#include <memory>

#include "GamesEngine/RHI/RHIShader.h"
#include "GamesEngine/RHI/Types.h"

namespace ge::rhi
{
    class RHIPipeline
    {
    public:
        virtual ~RHIPipeline() = default;

        virtual bool IsValid() const = 0;
        virtual const PipelineDesc& GetDesc() const = 0;
    };
}
