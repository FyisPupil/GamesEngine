#pragma once
// =============================================================================
// SandboxLayer：阶段 04 验收
//   - 用 Scene 承载 1000 个实体（Transform + Material）
//   - 摄像机是场景里的实体，CameraSystem 从 Transform 推导视图矩阵
//   - 父子层级：一个 Root 带若干子实体，验证世界矩阵传播
//   - 场景序列化：启动时存盘再读回，验证往返一致
// =============================================================================
#include "GamesEngine/Core/Event.h"
#include "GamesEngine/Core/Layer.h"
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
        void UpdateCameraFromController();
        void UpdateWindowTitle();
        void OnSerializationSmokeTest();

        bool OnKeyPressed(ge::KeyPressedEvent& event);
        bool OnWindowResize(ge::WindowResizeEvent& event);

        ge::Scene m_Scene{"SandboxScene"};
        ge::Entity m_CameraEntity = ge::NullEntity;
        ge::CameraController m_CameraController;

        float m_StatsAccumulator = 0.0f;
        unsigned int m_StatsFrames = 0;
        unsigned int m_UpdateCount = 0;
        float m_TitleAccumulator = 0.0f;
        double m_LastSceneUpdateMs = 0.0;
    };
}
