#include "SandboxLayer.h"

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <string>

#include "GamesEngine/Core/Application.h"
#include "GamesEngine/Core/FileSystem.h"
#include "GamesEngine/Core/Log.h"
#include "GamesEngine/Platform/Input.h"
#include "GamesEngine/RHI/BackendFactory.h"
#include "GamesEngine/Scene/Components/CameraComponent.h"
#include "GamesEngine/Scene/Components/MaterialComponent.h"
#include "GamesEngine/Scene/Components/TransformComponent.h"
#include "GamesEngine/Scene/SceneSerializer.h"
#include "OpenGLBackend.h"

namespace sandbox
{
    namespace
    {
        constexpr std::uint32_t kDemoEntityCount = 1000;

        struct TriangleVertex
        {
            glm::vec3 Position;
            glm::vec3 Color;
        };

        const char* kTriangleVertexShader = R"(#version 450 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aColor;

out vec3 vColor;

void main()
{
    vColor = aColor;
    gl_Position = vec4(aPosition, 1.0);
}
)";

        const char* kTriangleFragmentShader = R"(#version 450 core
in vec3 vColor;
out vec4 FragColor;

void main()
{
    FragColor = vec4(vColor, 1.0);
}
)";
    }

    SandboxLayer::SandboxLayer() : Layer("SandboxLayer") {}

    SandboxLayer::~SandboxLayer() = default;

    void SandboxLayer::OnAttach()
    {
        auto& window = ge::Application::Get().GetWindow();
        GE_INFO("窗口 {0}x{1} / framebuffer {2}x{3}（高 DPI 下两者不同，viewport 用后者）",
                window.GetWidth(), window.GetHeight(), window.GetFramebufferWidth(), window.GetFramebufferHeight());
        m_Scene.OnViewportResize(window.GetFramebufferWidth(), window.GetFramebufferHeight());

        // ---- 摄像机实体 ----
        m_CameraEntity = m_Scene.CreateEntity("Main Camera");
        auto& cameraTransform = m_Scene.GetRegistry().AddComponent<ge::TransformComponent>(m_CameraEntity);
        cameraTransform.Position = m_CameraController.GetPosition();
        cameraTransform.Rotation = m_CameraController.GetEulerRotations();
        cameraTransform.Dirty = true;
        m_Scene.GetRegistry().AddComponent<ge::CameraComponent>(m_CameraEntity, 60.0f, 0.1f, 1000.0f);

        BuildDemoScene(kDemoEntityCount);

        // ---- 层级验证：Root 带 4 个孩子 ----
        const ge::Entity root = m_Scene.CreateEntity("Root");
        auto& rootTransform = m_Scene.GetRegistry().AddComponent<ge::TransformComponent>(root);
        rootTransform.Position = {3.0f, 0.0f, 0.0f};
        rootTransform.Dirty = true;

        for (int i = 0; i < 4; ++i)
        {
            const ge::Entity child = m_Scene.CreateEntity("Child " + std::to_string(i));
            auto& childTransform = m_Scene.GetRegistry().AddComponent<ge::TransformComponent>(child);
            childTransform.Position = {0.0f, 0.0f, static_cast<float>(i) * 1.5f};
            childTransform.Dirty = true;
            m_Scene.SetParent(child, root);
        }

        m_Scene.OnUpdate(0.0f); // 先算一遍矩阵

        GE_INFO("场景就绪：{0} 个实体，{1} 个系统", m_Scene.GetRegistry().GetEntityCount(),
                m_Scene.GetSystems().size());

        OnSerializationSmokeTest();

        // ---- 渲染初始化（阶段 05）----
        if (!InitializeRendering())
        {
            GE_CORE_ERROR("渲染初始化失败：本阶段需要 OpenGL 4.5 上下文");
        }

        GE_INFO("操作：WASD 移动 / QE 升降 / Shift 加速 / F1 锁定鼠标 / ESC 退出");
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

        CreateTriangleResources();

        const bool ready = m_VertexBuffer != nullptr && m_Pipeline != nullptr && m_CommandBuffer != nullptr;
        if (ready)
        {
            GE_INFO("RHI 渲染就绪：{0} / {1}", m_Device->GetBackendName(), m_Device->GetAdapterName());
        }
        return ready;
    }

    void SandboxLayer::CreateTriangleResources()
    {
        const TriangleVertex vertices[3] = {
            {{0.0f, 0.60f, 0.0f}, {1.00f, 0.35f, 0.35f}},
            {{0.62f, -0.50f, 0.0f}, {0.35f, 1.00f, 0.45f}},
            {{-0.62f, -0.50f, 0.0f}, {0.35f, 0.45f, 1.00f}},
        };

        ge::rhi::BufferDesc bufferDesc;
        bufferDesc.Size = sizeof(vertices);
        bufferDesc.Usage = ge::rhi::BufferUsage::Vertex;
        m_VertexBuffer = m_Device->CreateBuffer(bufferDesc, vertices);

        ge::rhi::ShaderDesc shaderDesc;
        shaderDesc.DebugName = "SandboxTriangle";
        shaderDesc.VertexSource = kTriangleVertexShader;
        shaderDesc.FragmentSource = kTriangleFragmentShader;
        m_Shader = m_Device->CreateShader(shaderDesc); // unique_ptr -> shared_ptr

        ge::rhi::PipelineDesc pipelineDesc;
        pipelineDesc.Shader = m_Shader;
        pipelineDesc.Layout.Stride = sizeof(TriangleVertex);
        pipelineDesc.Layout.Attributes = {
            {0, 3, static_cast<std::uint32_t>(offsetof(TriangleVertex, Position)), false},
            {1, 3, static_cast<std::uint32_t>(offsetof(TriangleVertex, Color)), false},
        };
        pipelineDesc.Topology = ge::rhi::PrimitiveTopology::TriangleList;
        pipelineDesc.Cull = ge::rhi::CullMode::None;
        pipelineDesc.DepthTest = false; // 三角形直接在 NDC，不参与深度
        pipelineDesc.DepthWrite = false;
        pipelineDesc.Blend = ge::rhi::BlendMode::Disabled;
        m_Pipeline = m_Device->CreatePipeline(pipelineDesc);

        m_CommandBuffer = m_Device->CreateCommandBuffer();
    }

    void SandboxLayer::RenderFrame()
    {
        if (!m_Device || !m_CommandBuffer || !m_Pipeline)
        {
            return;
        }

        const auto& window = ge::Application::Get().GetWindow();

        ge::rhi::RenderPassDesc pass;
        // 必须用 framebuffer（物理像素）尺寸：高 DPI 下窗口逻辑尺寸与渲染目标不一致
        pass.ViewportSize = {0, 0, window.GetFramebufferWidth(), window.GetFramebufferHeight()};

        m_Device->BeginFrame();
        m_CommandBuffer->Begin();
        m_CommandBuffer->BeginRenderPass(pass);
        m_CommandBuffer->SetPipeline(m_Pipeline.get());
        m_CommandBuffer->BindVertexBuffer(m_VertexBuffer.get());
        m_CommandBuffer->Draw(3);
        m_CommandBuffer->EndRenderPass();
        m_CommandBuffer->End();
        m_Device->EndFrame();
    }

    void SandboxLayer::BuildDemoScene(std::uint32_t entityCount)
    {
        const auto start = std::chrono::high_resolution_clock::now();
        auto& registry = m_Scene.GetRegistry();

        constexpr std::uint32_t columns = 10;
        for (std::uint32_t i = 0; i < entityCount; ++i)
        {
            const ge::Entity entity = m_Scene.CreateEntity("Entity " + std::to_string(i));

            auto& transform = registry.AddComponent<ge::TransformComponent>(entity);
            transform.Position = {static_cast<float>(i % columns) * 1.2f - 6.0f,
                                  0.0f,
                                  static_cast<float>(i / columns) * 1.2f - 60.0f};
            transform.Rotation = {0.0f, static_cast<float>(i % 360), 0.0f};
            transform.Dirty = true;

            auto& material = registry.AddComponent<ge::MaterialComponent>(entity);
            material.Albedo = {0.35f + 0.6f * static_cast<float>(i % 7) / 7.0f, 0.4f,
                               0.9f - 0.5f * static_cast<float>(i % 5) / 5.0f, 1.0f};
            material.Roughness = 0.35f;
        }

        const auto end = std::chrono::high_resolution_clock::now();
        GE_INFO("创建 {0} 个实体耗时 {1:.2f} ms", entityCount,
                std::chrono::duration<double, std::milli>(end - start).count());
    }

    void SandboxLayer::OnSerializationSmokeTest()
    {
        const auto path = std::filesystem::temp_directory_path() / "gamesengine_sandbox_scene.json";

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
        m_CommandBuffer.reset();
        m_Pipeline.reset();
        m_Shader.reset();
        m_VertexBuffer.reset();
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

    void SandboxLayer::OnUpdate(float deltaTime)
    {
        ++m_UpdateCount;

        if (ge::Input::IsKeyPressed(ge::Key::Escape))
        {
            GE_INFO("检测到 ESC，请求关闭");
            ge::Application::Get().Close();
            return;
        }

        // 1) 输入 → 摄像机实体 Transform
        m_CameraController.OnUpdate(deltaTime);
        UpdateCameraFromController();

        // 2) 场景系统：Movement → Transform → Camera
        const auto start = std::chrono::high_resolution_clock::now();
        m_Scene.OnUpdate(deltaTime);
        const auto end = std::chrono::high_resolution_clock::now();
        m_LastSceneUpdateMs = std::chrono::duration<double, std::milli>(end - start).count();

        // 3) RHI 渲染
        RenderFrame();

        // 4) 标题 & 统计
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
            const auto& timer = ge::Application::Get().GetTimer();
            const glm::vec3 cameraPosition = m_CameraController.GetPosition();

            GE_INFO("FPS {0:.1f} | 实体 {1} | 场景 {2:.3f} ms/帧 | 摄像机 ({3:.2f}, {4:.2f}, {5:.2f}) | {6}",
                    fps, m_Scene.GetRegistry().GetEntityCount(), m_LastSceneUpdateMs,
                    cameraPosition.x, cameraPosition.y, cameraPosition.z,
                    m_Device ? m_Device->GetBackendName() : "无 RHI");

            (void)timer;
            m_StatsAccumulator = 0.0f;
            m_StatsFrames = 0;
        }
    }

    void SandboxLayer::UpdateWindowTitle()
    {
        const glm::vec3& p = m_CameraController.GetPosition();

        char buffer[256] = {};
        const int written = std::snprintf(buffer, sizeof(buffer),
                                          "GamesEngine Sandbox | %zu entities | pos(%.2f, %.2f, %.2f) | scene %.3f ms | %s",
                                          m_Scene.GetRegistry().GetEntityCount(), p.x, p.y, p.z, m_LastSceneUpdateMs,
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
