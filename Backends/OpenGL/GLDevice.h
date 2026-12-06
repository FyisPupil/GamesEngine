#pragma once
// =============================================================================
// GLDevice：RHIDevice 的 OpenGL 实现
// 负责在已有 GL 上下文的线程上加载函数、查询驱动信息、充当资源工厂。
// =============================================================================
#include <string>
#include <vector>

#include "GamesEngine/RHI/RHIDevice.h"

namespace ge::rhi
{
    class GLDevice final : public RHIDevice
    {
    public:
        explicit GLDevice(const DeviceDesc& desc);
        ~GLDevice() override;

        GLDevice(const GLDevice&) = delete;
        GLDevice& operator=(const GLDevice&) = delete;

        GraphicsAPI GetAPI() const override { return GraphicsAPI::OpenGL; }
        const char* GetBackendName() const override { return "OpenGL 4.5 (core)"; }
        const std::string& GetAdapterName() const override { return m_AdapterName; }

        std::unique_ptr<RHIBuffer> CreateBuffer(const BufferDesc& desc, const void* initialData = nullptr) override;
        std::unique_ptr<RHIShader> CreateShader(const ShaderDesc& desc) override;
        std::unique_ptr<RHIPipeline> CreatePipeline(const PipelineDesc& desc) override;
        std::unique_ptr<RHICommandBuffer> CreateCommandBuffer() override;

        std::unique_ptr<RHITexture> CreateTexture(const TextureDesc& desc, const void* initialData = nullptr) override;
        std::unique_ptr<RHISampler> CreateSampler(const SamplerDesc& desc) override;
        std::unique_ptr<RHIFramebuffer> CreateFramebuffer(const FramebufferDesc& desc) override;

        bool ReadPixels(RHIFramebuffer* framebuffer,
                        std::uint32_t width,
                        std::uint32_t height,
                        std::vector<std::uint8_t>& out) override;

        void WaitIdle() override;
        void BeginFrame() override;
        void EndFrame() override;

        bool IsValid() const { return m_Valid; }

    private:
        std::string m_AdapterName;
        bool m_Valid = false;
    };
}
