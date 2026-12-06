#pragma once
// =============================================================================
// SandboxLayer：阶段 04~07 验收
//   - ECS/Scene：1000 个实体 + 层级 + 序列化往返
//   - RHI + Renderer：通过 Renderer 把场景里的网格实体渲染出来
//   Sandbox 只负责搭场景，不再直接操作任何 GPU 资源。
// =============================================================================
#include <memory>

#include "GamesEngine/Core/Event.h"
#include "GamesEngine/Core/Layer.h"
#include "GamesEngine/Render/Camera/CameraController.h"
#include "GamesEngine/Scene/Scene.h"

namespace ge
{
    class Renderer;

    namespace rhi
    {
        class RHIDevice;
    }
}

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
        void BuildCubeLattice(std::uint32_t entityCount);
        void AddLights();
        void OnSerializationSmokeTest();

        bool InitializeRendering();
        void RenderFrame();

        void UpdateCameraFromController();
        void UpdateWindowTitle();

        bool OnKeyPressed(ge::KeyPressedEvent& event);
        bool OnWindowResize(ge::WindowResizeEvent& event);

        // ---- 场景 ----
        ge::Scene m_Scene{"SandboxScene"};
        ge::Entity m_CameraEntity = ge::NullEntity;
        ge::CameraController m_CameraController;

        // ---- 渲染 ----
        std::unique_ptr<ge::rhi::RHIDevice> m_Device;
        std::unique_ptr<ge::Renderer> m_Renderer;

        // ---- 统计 ----
        float m_StatsAccumulator = 0.0f;
        unsigned int m_StatsFrames = 0;
        unsigned int m_UpdateCount = 0;
        float m_TitleAccumulator = 0.0f;
        double m_LastSceneUpdateMs = 0.0;
    };
}
