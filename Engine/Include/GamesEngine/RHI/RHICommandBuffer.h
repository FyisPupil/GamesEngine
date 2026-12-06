#pragma once
// =============================================================================
// RHICommandBuffer：渲染命令记录器
//
// OpenGL 后端上是「立即执行」的薄封装；Vulkan 后端上会变成真正的
// VkCommandBuffer 录制。因此这里的调用顺序按「录制」语义设计：
//   Begin → BeginRenderPass → SetPipeline → Bind* → Draw* → EndRenderPass → End
// =============================================================================
#include <cstdint>

#include "GamesEngine/RHI/RHIBuffer.h"
#include "GamesEngine/RHI/RHIPipeline.h"
#include "GamesEngine/RHI/Types.h"

namespace ge::rhi
{
    class RHICommandBuffer
    {
    public:
        virtual ~RHICommandBuffer() = default;

        virtual void Begin() = 0;
        virtual void End() = 0;

        virtual void BeginRenderPass(const RenderPassDesc& desc) = 0;
        virtual void EndRenderPass() = 0;

        virtual void SetPipeline(RHIPipeline* pipeline) = 0;
        virtual void BindVertexBuffer(RHIBuffer* buffer, std::uint32_t offset = 0) = 0;
        virtual void BindIndexBuffer(RHIBuffer* buffer, IndexFormat format = IndexFormat::UInt32) = 0;

        virtual void Draw(std::uint32_t vertexCount, std::uint32_t firstVertex = 0) = 0;
        virtual void DrawIndexed(std::uint32_t indexCount, std::uint32_t firstIndex = 0) = 0;
    };
}
