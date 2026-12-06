#pragma once
// =============================================================================
// SandboxLayer：阶段 04~06 验收
//   - Scene：1000 个实体 + 父子层级 + 序列化往返（阶段 04）
//   - RHI：通过抽象接口创建 buffer/texture/sampler/pipeline（阶段 05、06）
//   - 渲染：旋转的带纹理立方体，使用场景摄像机的 MVP 矩阵
//   Sandbox 全程只用 rhi:: 接口，不出现任何 gl* 调用。
// =============================================================================
#include <memory>

#include "GamesEngine/Core/Event.h"
#include "GamesEngine/Core/Layer.h"
#include "GamesEngine/RHI/RHIDevice.h"
#include "GamesEngine/Render/Camera/CameraController.h"
#include "GamesEngine/Scene/Scene.h"

namespace sandbox
{
    class SandboxLayer final : public ge::Layer
    {
    public:
        SandboxLayer();
        ~SandboxLayer() override;

        void OnAttach() override;
        void OnDetach() override;
        void OnUpdate(float deltaTime) override;
        void OnEvent(ge::Event& event) override;

    private:
        void BuildDemoScene(std::uint32_t entityCount);
        void OnSerializationSmokeTest();

        bool InitializeRendering();
        void CreateCubeResources();
        void CreateCheckerTexture();
        void RenderFrame(float deltaTime);

        void UpdateCameraFromController();
        void UpdateWindowTitle();

        bool OnKeyPressed(ge::KeyPressedEvent& event);
        bool OnWindowResize(ge::WindowResizeEvent& event);

        // ---- 场景 ----
        ge::Scene m_Scene{"SandboxScene"};
        ge::Entity m_CameraEntity = ge::NullEntity;
        ge::CameraController m_CameraController;

        // ---- RHI ----
        std::unique_ptr<ge::rhi::RHIDevice> m_Device;
        std::unique_ptr<ge::rhi::RHIBuffer> m_VertexBuffer;
        std::unique_ptr<ge::rhi::RHIBuffer> m_IndexBuffer;
        std::unique_ptr<ge::rhi::RHITexture> m_Texture;
        std::unique_ptr<ge::rhi::RHISampler> m_Sampler;
        std::shared_ptr<ge::rhi::RHIShader> m_Shader;
        std::unique_ptr<ge::rhi::RHIPipeline> m_Pipeline;
        std::unique_ptr<ge::rhi::RHICommandBuffer> m_CommandBuffer;

        float m_CubeAngleDegrees = 0.0f;
        std::uint32_t m_IndexCount = 0;

        // ---- 统计 ----
        float m_StatsAccumulator = 0.0f;
        unsigned int m_StatsFrames = 0;
        unsigned int m_UpdateCount = 0;
        float m_TitleAccumulator = 0.0f;
        double m_LastSceneUpdateMs = 0.0;
    };
}
