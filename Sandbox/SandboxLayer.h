#pragma once
// =============================================================================
// SandboxLayer：阶段 04~05 验收
//   - Scene：1000 个实体 + 父子层级 + 序列化往返（阶段 04）
//   - RHI：通过抽象接口创建 buffer/shader/pipeline，画出第一个三角形（阶段 05）
//   注意：Sandbox 全程只用 rhi:: 接口，不出现任何 gl* 调用。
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
        void CreateTriangleResources();
        void RenderFrame();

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
        std::shared_ptr<ge::rhi::RHIShader> m_Shader;
        std::unique_ptr<ge::rhi::RHIPipeline> m_Pipeline;
        std::unique_ptr<ge::rhi::RHICommandBuffer> m_CommandBuffer;

        // ---- 统计 ----
        float m_StatsAccumulator = 0.0f;
        unsigned int m_StatsFrames = 0;
        unsigned int m_UpdateCount = 0;
        float m_TitleAccumulator = 0.0f;
        double m_LastSceneUpdateMs = 0.0;
    };
}
