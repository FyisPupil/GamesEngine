#include "SandboxLayer.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>

#include "GamesEngine/Core/Application.h"
#include "GamesEngine/Core/FileSystem.h"
#include "GamesEngine/Core/Log.h"
#include "GamesEngine/Platform/Input.h"
#include "GamesEngine/RHI/BackendFactory.h"
#include "GamesEngine/RHI/RHIDevice.h"
#include "GamesEngine/Render/Geometry/CubeGeometry.h"
#include "GamesEngine/Renderer/Renderer.h"
#include "GamesEngine/Scene/Components/CameraComponent.h"
#include "GamesEngine/Scene/Components/LightComponent.h"
#include "GamesEngine/Scene/Components/MaterialComponent.h"
#include "GamesEngine/Scene/Components/MeshComponent.h"
#include "GamesEngine/Scene/Components/TransformComponent.h"
#include "GamesEngine/Scene/SceneSerializer.h"
#include "OpenGLBackend.h"

namespace sandbox
{
    namespace
    {
        constexpr std::uint32_t kDemoEntityCount = 1000;
        constexpr float kCubeHalfExtent = 0.5f;
        constexpr float kCubeSpacing = 1.35f;
        constexpr const char* kCubeMeshName = "primitive://cube";

        // 只用少量颜色 + 粗糙度分档，让 1000 个实体落在少量材质桶里（材质分桶才有意义）
        const glm::vec3 kPalette[6] = {
            {0.86f, 0.42f, 0.36f}, {0.42f, 0.70f, 0.86f}, {0.55f, 0.82f, 0.48f},
            {0.90f, 0.76f, 0.40f}, {0.72f, 0.52f, 0.86f}, {0.85f, 0.85f, 0.88f},
        };
        const float kRoughnessBands[3] = {0.22f, 0.5f, 0.85f};
    }

    SandboxLayer::SandboxLayer() : Layer("SandboxLayer") {}

    SandboxLayer::~SandboxLayer() = default;

    void SandboxLayer::OnAttach()
    {
        auto& window = ge::Application::Get().GetWindow();
        m_Scene.OnViewportResize(window.GetFramebufferWidth(), window.GetFramebufferHeight());

        // ---- 摄像机实体：站在格点外面看向中心 ----
        m_CameraEntity = m_Scene.CreateEntity("Main Camera");
        m_CameraController.SetPosition({0.0f, 6.0f, 18.0f});
        m_CameraController.SetYawPitch(-90.0f, -6.4f);

        auto& cameraTransform = m_Scene.GetRegistry().AddComponent<ge::TransformComponent>(m_CameraEntity);
        cameraTransform.Position = m_CameraController.GetPosition();
        cameraTransform.Rotation = m_CameraController.GetEulerRotations();
        cameraTransform.Dirty = true;
        m_Scene.GetRegistry().AddComponent<ge::CameraComponent>(m_CameraEntity, 55.0f, 0.1f, 500.0f);

        BuildCubeLattice(kDemoEntityCount);
        AddLights();

        // ---- 层级验证：Root 带 4 个孩子（子节点也带网格） ----
        const ge::Entity root = m_Scene.CreateEntity("Root");
        auto& rootTransform = m_Scene.GetRegistry().AddComponent<ge::TransformComponent>(root);
        rootTransform.Position = {0.0f, 9.0f, 0.0f};
        rootTransform.Dirty = true;

        for (int i = 0; i < 4; ++i)
        {
            const ge::Entity child = m_Scene.CreateEntity("Child " + std::to_string(i));
            auto& childTransform = m_Scene.GetRegistry().AddComponent<ge::TransformComponent>(child);
            childTransform.Position = {static_cast<float>(i) * 2.0f - 3.0f, 0.0f, 0.0f};
            childTransform.Scale = glm::vec3(0.6f);
            childTransform.Dirty = true;

            auto& childMesh = m_Scene.GetRegistry().AddComponent<ge::MeshComponent>(child);
            childMesh.SourcePath = kCubeMeshName;

            auto& childMaterial = m_Scene.GetRegistry().AddComponent<ge::MaterialComponent>(child);
            childMaterial.Albedo = {0.95f, 0.75f, 0.35f, 1.0f};

            m_Scene.SetParent(child, root);
        }

        m_Scene.OnUpdate(0.0f); // 先算一遍矩阵

        GE_INFO("场景就绪：{0} 个实体，{1} 个系统", m_Scene.GetRegistry().GetEntityCount(),
                m_Scene.GetSystems().size());

        OnSerializationSmokeTest();

        if (!InitializeRendering())
        {
            GE_CORE_ERROR("渲染初始化失败：本阶段需要 OpenGL 4.5 上下文");
        }

        GE_INFO("操作：WASD 移动 / QE 升降 / Shift 加速 / Ctrl 减速 / 右键拖动转视角 / F1 锁定鼠标 / ESC 退出");
    }

    bool SandboxLayer::InitializeRendering()
    {
        ge::rhi::RegisterOpenGLBackend();

        ge::rhi::DeviceDesc deviceDesc;
        deviceDesc.TargetWindow = &ge::Application::Get().GetWindow();
        deviceDesc.VSync = true;

        m_Device = ge::rhi::CreateDevice(ge::rhi::GraphicsAPI::OpenGL, deviceDesc);
        if (!m_Device)
        {
            return false;
        }

        m_Renderer = std::make_unique<ge::Renderer>(*m_Device);
        if (!m_Renderer->IsValid())
        {
            GE_CORE_ERROR("Renderer 初始化失败");
            return false;
        }

        const auto vertices = ge::geometry::MakeCubeVertices(kCubeHalfExtent);
        const auto indices = ge::geometry::MakeCubeIndices();
        const ge::MeshHandle cubeMesh = m_Renderer->CreateMeshFromGeometry(
            kCubeMeshName, vertices.data(), static_cast<std::uint32_t>(vertices.size()),
            indices.data(), static_cast<std::uint32_t>(indices.size()));
        if (cubeMesh == ge::kInvalidMeshHandle)
        {
            GE_CORE_ERROR("立方体网格创建失败");
            return false;
        }

        m_Renderer->SetAmbient(0.05f);
        m_Renderer->SetClearColor({0.008f, 0.010f, 0.016f, 1.0f});
        m_Renderer->SetExposure(1.0f);

        GE_INFO("渲染就绪：{0} / {1}", m_Device->GetBackendName(), m_Device->GetAdapterName());
        return true;
    }

    void SandboxLayer::BuildCubeLattice(std::uint32_t entityCount)
    {
        const auto start = std::chrono::high_resolution_clock::now();
        auto& registry = m_Scene.GetRegistry();

        // 1000 = 10 x 10 x 10，以原点为中心排布
        const std::uint32_t side = static_cast<std::uint32_t>(std::round(std::cbrt(static_cast<double>(entityCount))));
        const std::uint32_t columns = side > 0 ? side : 1;
        const float offset = static_cast<float>(columns - 1) * 0.5f;

        for (std::uint32_t i = 0; i < entityCount; ++i)
        {
            const std::uint32_t x = i % columns;
            const std::uint32_t y = (i / columns) % columns;
            const std::uint32_t z = i / (columns * columns);

            const ge::Entity entity = m_Scene.CreateEntity("Cube " + std::to_string(i));

            auto& transform = registry.AddComponent<ge::TransformComponent>(entity);
            transform.Position = {(static_cast<float>(x) - offset) * kCubeSpacing,
                                  (static_cast<float>(y) - offset) * kCubeSpacing + 2.0f,
                                  (static_cast<float>(z) - offset) * kCubeSpacing};
            transform.Dirty = true;

            auto& mesh = registry.AddComponent<ge::MeshComponent>(entity);
            mesh.SourcePath = kCubeMeshName;

            auto& material = registry.AddComponent<ge::MaterialComponent>(entity);
            material.Albedo = glm::vec4(kPalette[i % 6u], 1.0f);
            material.Roughness = kRoughnessBands[i % 3u];
            material.Metallic = (i % 9u == 0u) ? 0.9f : 0.05f;
            material.AmbientOcclusion = 1.0f;
        }

        const auto end = std::chrono::high_resolution_clock::now();
        GE_INFO("创建 {0} 个立方体实体（{1}x{1}x{1} 格点）耗时 {2:.2f} ms", entityCount, columns,
                std::chrono::duration<double, std::milli>(end - start).count());
    }

    void SandboxLayer::AddLights()
    {
        auto& registry = m_Scene.GetRegistry();

        // ---- 太阳：方向光，从右上前方照下来 ----
        const ge::Entity sun = m_Scene.CreateEntity("Sun");
        auto& sunTransform = registry.AddComponent<ge::TransformComponent>(sun);
        sunTransform.Rotation = {-50.0f, 35.0f, 0.0f};
        sunTransform.Dirty = true;

        auto& sunLight = registry.AddComponent<ge::LightComponent>(sun);
        sunLight.Type = ge::LightType::Directional;
        sunLight.Color = {1.0f, 0.96f, 0.88f};
        sunLight.Intensity = 2.4f;

        // ---- 三个彩色点光：红 / 绿 / 蓝，环绕格点 ----
        const glm::vec3 pointColors[3] = {{1.0f, 0.28f, 0.22f}, {0.25f, 1.0f, 0.38f}, {0.28f, 0.45f, 1.0f}};
        for (int i = 0; i < 3; ++i)
        {
            const ge::Entity lightEntity = m_Scene.CreateEntity("Point Light " + std::to_string(i));

            auto& transform = registry.AddComponent<ge::TransformComponent>(lightEntity);
            const float angle = static_cast<float>(i) * 2.0944f; // 120°
            transform.Position = {std::cos(angle) * 7.0f, 4.5f, std::sin(angle) * 7.0f};
            transform.Dirty = true;

            auto& light = registry.AddComponent<ge::LightComponent>(lightEntity);
            light.Type = ge::LightType::Point;
            light.Color = pointColors[i];
            light.Intensity = 10.0f;
            light.Range = 18.0f;
        }

        // ---- 顶部聚光：模拟舞台灯，朝下照 ----
        const ge::Entity spotEntity = m_Scene.CreateEntity("Spot Light");
        auto& spotTransform = registry.AddComponent<ge::TransformComponent>(spotEntity);
        spotTransform.Position = {0.0f, 16.0f, 0.0f};
        spotTransform.Rotation = {-90.0f, 0.0f, 0.0f}; // 光线沿 -Y
        spotTransform.Dirty = true;

        auto& spotLight = registry.AddComponent<ge::LightComponent>(spotEntity);
        spotLight.Type = ge::LightType::Spot;
        spotLight.Color = {1.0f, 0.98f, 0.92f};
        spotLight.Intensity = 26.0f;
        spotLight.Range = 45.0f;
        spotLight.InnerConeDegrees = 16.0f;
        spotLight.OuterConeDegrees = 30.0f;

        GE_INFO("光源：1 个方向光 + 3 个点光 + 1 个聚光");
    }

    void SandboxLayer::OnSerializationSmokeTest()
    {
        const auto path = ge::FileSystem::GetExecutableDir() / "Saved" / "sandbox_scene.json";

        const auto saveStart = std::chrono::high_resolution_clock::now();
        if (!ge::SceneSerializer::Save(m_Scene, path))
        {
            return;
        }
        const auto saveEnd = std::chrono::high_resolution_clock::now();

        ge::Scene restored("RestoredScene");
        const auto loadStart = std::chrono::high_resolution_clock::now();
        if (!ge::SceneSerializer::Load(restored, path))
        {
            return;
        }
        const auto loadEnd = std::chrono::high_resolution_clock::now();

        GE_INFO("序列化往返：原始 {0} 实体 → 还原 {1} 实体 | 保存 {2:.2f} ms / 加载 {3:.2f} ms",
                m_Scene.GetRegistry().GetEntityCount(), restored.GetRegistry().GetEntityCount(),
                std::chrono::duration<double, std::milli>(saveEnd - saveStart).count(),
                std::chrono::duration<double, std::milli>(loadEnd - loadStart).count());
    }

    void SandboxLayer::OnDetach()
    {
        if (m_Device)
        {
            m_Device->WaitIdle();
        }

        m_Renderer.reset();
        m_Device.reset();

        GE_INFO("SandboxLayer 已卸载（共 {0} 次 OnUpdate）", m_UpdateCount);
    }

    void SandboxLayer::UpdateCameraFromController()
    {
        auto& registry = m_Scene.GetRegistry();
        if (auto* transform = registry.TryGetComponent<ge::TransformComponent>(m_CameraEntity))
        {
            transform->Position = m_CameraController.GetPosition();
            transform->Rotation = m_CameraController.GetEulerRotations();
            transform->Dirty = true;
        }
    }

    void SandboxLayer::RenderFrame()
    {
        if (!m_Renderer)
        {
            return;
        }

        const auto& window = ge::Application::Get().GetWindow();
        m_Renderer->SetViewportSize(window.GetFramebufferWidth(), window.GetFramebufferHeight());

        m_Device->BeginFrame();
        m_Renderer->Render(m_Scene);
        m_Device->EndFrame();
    }

    void SandboxLayer::OnUpdate(float deltaTime)
    {
        ++m_UpdateCount;

        if (ge::Input::IsKeyPressed(ge::Key::Escape))
        {
            GE_INFO("检测到 ESC，请求关闭");
            ge::Application::Get().Close();
            return;
        }

        m_CameraController.OnUpdate(deltaTime);
        UpdateCameraFromController();

        const auto sceneStart = std::chrono::high_resolution_clock::now();
        m_Scene.OnUpdate(deltaTime);
        const auto sceneEnd = std::chrono::high_resolution_clock::now();
        m_LastSceneUpdateMs = std::chrono::duration<double, std::milli>(sceneEnd - sceneStart).count();

        RenderFrame();

        m_TitleAccumulator += deltaTime;
        if (m_TitleAccumulator >= 0.25f)
        {
            m_TitleAccumulator = 0.0f;
            UpdateWindowTitle();
        }

        m_StatsAccumulator += deltaTime;
        ++m_StatsFrames;
        if (m_StatsAccumulator >= 2.0f)
        {
            const float fps = m_StatsAccumulator > 0.0f ? static_cast<float>(m_StatsFrames) / m_StatsAccumulator : 0.0f;
            const auto& stats = m_Renderer ? m_Renderer->GetStats() : ge::RendererStats{};
            const glm::vec3 cameraPosition = m_CameraController.GetPosition();

            GE_INFO("FPS {0:.1f} | 实体 {1} | 可见 {2} | 批次 {3} | Draw {4} | 实例 {5} | 材质切换 {6} 网格切换 {7} 光源 {8} | 场景 {9:.2f}ms 收集 {10:.2f}ms 排序 {11:.3f}ms 阴影 {12:.2f}ms 提交 {13:.2f}ms | 摄像机 ({14:.1f}, {15:.1f}, {16:.1f}) yaw {17:.1f} pitch {18:.1f}",
                    fps, m_Scene.GetRegistry().GetEntityCount(), stats.VisibleMeshes, stats.Batches,
                    stats.DrawCalls, stats.Instances, stats.MaterialSwitches, stats.MeshSwitches, stats.LightsUsed,
                    m_LastSceneUpdateMs, stats.CollectTimeMs, stats.SortTimeMs, stats.ShadowTimeMs, stats.SubmitTimeMs,
                    cameraPosition.x, cameraPosition.y, cameraPosition.z,
                    m_CameraController.GetYaw(), m_CameraController.GetPitch());

            m_StatsAccumulator = 0.0f;
            m_StatsFrames = 0;
        }
    }

    void SandboxLayer::UpdateWindowTitle()
    {
        const glm::vec3& p = m_CameraController.GetPosition();
        const auto& stats = m_Renderer ? m_Renderer->GetStats() : ge::RendererStats{};

        char buffer[256] = {};
        const int written = std::snprintf(
            buffer, sizeof(buffer),
            "GamesEngine Sandbox | %u meshes / %u draws | pos(%.1f, %.1f, %.1f) | scene %.2f ms | %s",
            stats.VisibleMeshes, stats.DrawCalls, p.x, p.y, p.z, m_LastSceneUpdateMs,
            ge::Input::IsCursorLocked() ? "鼠标锁定 (F1 解锁)" : "F1 锁定鼠标");
        if (written > 0)
        {
            ge::Application::Get().GetWindow().SetTitle(buffer);
        }
    }

    void SandboxLayer::OnEvent(ge::Event& event)
    {
        ge::EventDispatcher dispatcher(event);
        dispatcher.Dispatch<ge::WindowResizeEvent>([this](ge::WindowResizeEvent& e) { return OnWindowResize(e); });
        dispatcher.Dispatch<ge::KeyPressedEvent>([this](ge::KeyPressedEvent& e) { return OnKeyPressed(e); });
    }

    bool SandboxLayer::OnKeyPressed(ge::KeyPressedEvent& event)
    {
        switch (static_cast<ge::Key>(event.GetKeyCode()))
        {
        case ge::Key::F1:
        {
            const bool locked = !ge::Input::IsCursorLocked();
            ge::Input::SetCursorMode(locked);
            GE_INFO("鼠标模式：{0}", locked ? "锁定" : "自由");
            return true;
        }
        default:
            return false;
        }
    }

    bool SandboxLayer::OnWindowResize(ge::WindowResizeEvent& event)
    {
        GE_INFO("窗口尺寸变化：{0}x{1}", event.GetWidth(), event.GetHeight());
        const auto& window = ge::Application::Get().GetWindow();
        m_Scene.OnViewportResize(window.GetFramebufferWidth(), window.GetFramebufferHeight());
        return false;
    }
}
