#pragma once
// =============================================================================
// RHICommandBuffer：渲染命令记录器
//
// OpenGL 后端上是「立即执行」的薄封装；Vulkan 后端上会变成真正的
// VkCommandBuffer 录制。调用顺序（录制语义）：
//   Begin → BeginRenderPass → SetPipeline → Bind*/SetUniform → Draw* → EndRenderPass → End
// 注意：SetUniform 依赖已绑定的管线（着色器程序），因此必须在 SetPipeline 之后调用。
// =============================================================================
#include <cstdint>

#include <glm/glm.hpp>

#include "GamesEngine/RHI/RHIBuffer.h"
#include "GamesEngine/RHI/RHIPipeline.h"
#include "GamesEngine/RHI/RHISampler.h"
#include "GamesEngine/RHI/RHITexture.h"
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
        // 实例缓冲：布局里 PerInstance 的属性从这里取数据；offsetBytes 用于同一帧内多批次共用一块缓冲
        virtual void BindInstanceBuffer(RHIBuffer* buffer, std::uint32_t offsetBytes = 0) = 0;

        // 纹理与采样器按槽位绑定（对应 GL 的 texture unit / Vulkan 的 binding）
        virtual void BindTexture(std::uint32_t slot, RHITexture* texture) = 0;
        virtual void BindSampler(std::uint32_t slot, RHISampler* sampler) = 0;

        // 按名字设置 uniform（阶段 07 之后会换成 uniform buffer + 描述符集）
        virtual void SetUniform(const char* name, float value) = 0;
        virtual void SetUniform(const char* name, int value) = 0;
        virtual void SetUniform(const char* name, const glm::vec2& value) = 0;
        virtual void SetUniform(const char* name, const glm::vec3& value) = 0;
        virtual void SetUniform(const char* name, const glm::vec4& value) = 0;
        virtual void SetUniform(const char* name, const glm::mat4& value) = 0;

        // 数组 uniform：name 传数组名（如 "uLightPositions"），一次上传 count 个元素。
        // 阶段 07 用它打包多光源；之后换成 uniform buffer 时这三个接口会退役。
        virtual void SetUniformArray(const char* name, const float* values, std::uint32_t count) = 0;
        virtual void SetUniformArray(const char* name, const int* values, std::uint32_t count) = 0;
        virtual void SetUniformArray(const char* name, const glm::vec3* values, std::uint32_t count) = 0;

        virtual void Draw(std::uint32_t vertexCount, std::uint32_t firstVertex = 0) = 0;
        virtual void DrawIndexed(std::uint32_t indexCount, std::uint32_t firstIndex = 0) = 0;
        virtual void DrawIndexedInstanced(std::uint32_t instanceCount,
                                          std::uint32_t indexCount,
                                          std::uint32_t firstIndex = 0) = 0;
    };
}
