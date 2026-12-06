#pragma once
// =============================================================================
// RHIDevice：图形设备（资源工厂 + 帧边界）
//
// Present 不在这里：阶段 05/06 的交换由 Platform 层（glfwSwapBuffers）负责，
// 阶段 11 做 Vulkan 时才需要真正的 RHISwapchain。
// =============================================================================
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "GamesEngine/RHI/RHIBuffer.h"
#include "GamesEngine/RHI/RHICommandBuffer.h"
#include "GamesEngine/RHI/RHIFramebuffer.h"
#include "GamesEngine/RHI/RHIPipeline.h"
#include "GamesEngine/RHI/RHISampler.h"
#include "GamesEngine/RHI/RHIShader.h"
#include "GamesEngine/RHI/RHITexture.h"
#include "GamesEngine/RHI/Types.h"

namespace ge::rhi
{
    class RHIDevice
    {
    public:
        virtual ~RHIDevice() = default;

        virtual GraphicsAPI GetAPI() const = 0;
        virtual const char* GetBackendName() const = 0;
        virtual const std::string& GetAdapterName() const = 0;

        virtual std::unique_ptr<RHIBuffer> CreateBuffer(const BufferDesc& desc, const void* initialData = nullptr) = 0;
        virtual std::unique_ptr<RHIShader> CreateShader(const ShaderDesc& desc) = 0;
        virtual std::unique_ptr<RHIPipeline> CreatePipeline(const PipelineDesc& desc) = 0;
        virtual std::unique_ptr<RHICommandBuffer> CreateCommandBuffer() = 0;

        virtual std::unique_ptr<RHITexture> CreateTexture(const TextureDesc& desc, const void* initialData = nullptr) = 0;
        virtual std::unique_ptr<RHISampler> CreateSampler(const SamplerDesc& desc) = 0;
        virtual std::unique_ptr<RHIFramebuffer> CreateFramebuffer(const FramebufferDesc& desc) = 0;

        // 同步读回颜色附件（RGBA8，行优先，原点在左下）。主要用于集成测试与截图。
        virtual bool ReadPixels(RHIFramebuffer* framebuffer,
                                std::uint32_t width,
                                std::uint32_t height,
                                std::vector<std::uint8_t>& out) = 0;

        // 等待 GPU 空闲（销毁资源前调用；OpenGL 上是 glFinish 语义）
        virtual void WaitIdle() = 0;

        virtual void BeginFrame() = 0;
        virtual void EndFrame() = 0;
    };
}
