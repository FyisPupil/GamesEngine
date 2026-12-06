#pragma once
// =============================================================================
// GLCommandBuffer：RHICommandBuffer 的 OpenGL 实现
// OpenGL 是状态机，所以这里的每个调用都立即作用于当前上下文；
// 接口上仍按「录制」语义设计，方便以后替换成 Vulkan。
// =============================================================================
#include <cstdint>

#include "GamesEngine/RHI/RHICommandBuffer.h"

namespace ge::rhi
{
    class GLBuffer;
    class GLPipeline;

    class GLCommandBuffer final : public RHICommandBuffer
    {
    public:
        GLCommandBuffer() = default;
        ~GLCommandBuffer() override = default;

        void Begin() override;
        void End() override;

        void BeginRenderPass(const RenderPassDesc& desc) override;
        void EndRenderPass() override;

        void SetPipeline(RHIPipeline* pipeline) override;
        void BindVertexBuffer(RHIBuffer* buffer, std::uint32_t offset = 0) override;
        void BindIndexBuffer(RHIBuffer* buffer, IndexFormat format = IndexFormat::UInt32) override;

        void Draw(std::uint32_t vertexCount, std::uint32_t firstVertex = 0) override;
        void DrawIndexed(std::uint32_t indexCount, std::uint32_t firstIndex = 0) override;

    private:
        GLPipeline* m_Pipeline = nullptr;
        GLBuffer* m_VertexBuffer = nullptr;
        GLBuffer* m_IndexBuffer = nullptr;
        unsigned int m_IndexType = 0;
        bool m_InRenderPass = false;
    };
}
