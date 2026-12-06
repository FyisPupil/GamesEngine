#include "SandboxLayer.h"

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "GamesEngine/Core/Application.h"
#include "GamesEngine/Core/FileSystem.h"
#include "GamesEngine/Core/Log.h"
#include "GamesEngine/Platform/Input.h"
#include "GamesEngine/RHI/BackendFactory.h"
#include "GamesEngine/Render/Geometry/CubeGeometry.h"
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
        constexpr float kCubeHalfExtent = 0.75f;
        constexpr std::uint32_t kCheckerSize = 64;
        constexpr std::uint32_t kCheckerBlockSize = 8;

        const char* kCubeVertexShader = R"(#version 450 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUv;

uniform mat4 uMVP;
uniform mat4 uModel;

out vec3 vWorldNormal;
out vec2 vUv;

void main()
{
    vUv = aUv;
    // 只有旋转和均匀缩放，法线直接用模型的 3x3 部分即可
    vWorldNormal = mat3(uModel) * aNormal;
    gl_Position = uMVP * vec4(aPosition, 1.0);
}
)";

        const char* kCubeFragmentShader = R"(#version 450 core
in vec3 vWorldNormal;
in vec2 vUv;

uniform sampler2D uTexture;
uniform vec3 uLightDirection; // 指向光源的单位向量
uniform vec3 uLightColor;
uniform float uAmbient;

out vec4 FragColor;

void main()
{
    vec3 normal = normalize(vWorldNormal);
    vec3 lightDir = normalize(uLightDirection);

    float lambert = max(dot(normal, lightDir), 0.0);
    vec3 baseColor = texture(uTexture, vUv).rgb;
    vec3 color = baseColor * (uAmbient + lambert * uLightColor);

    // 简单 gamma 校正，避免中间调过暗
    color = pow(color, vec3(1.0 / 2.2));
    FragColor = vec4(color, 1.0);
}
)";
    }

    SandboxLayer::SandboxLayer() : Layer("SandboxLayer") {}

    SandboxLayer::~SandboxLayer() = default;

    void SandboxLayer::OnAttach()
    {
        auto& window = ge::Application::Get().GetWindow();
        m_Scene.OnViewportResize(window.GetFramebufferWidth(), window.GetFramebufferHeight());

        // ---- 摄像机实体 ----
        m_CameraEntity = m_Scene.CreateEntity("Main Camera");
        auto& cameraTransform = m_Scene.GetRegistry().AddComponent<ge::TransformComponent>(m_CameraEntity);
        cameraTransform.Position = m_CameraController.GetPosition();
        cameraTransform.Rotation = m_CameraController.GetEulerRotations();
        cameraTransform.Dirty = true;
        m_Scene.GetRegistry().AddComponent<ge::CameraComponent>(m_CameraEntity, 55.0f, 0.1f, 1000.0f);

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

        CreateCubeResources();
        CreateCheckerTexture();

        const bool ready = m_VertexBuffer != nullptr && m_IndexBuffer != nullptr && m_Pipeline != nullptr &&
                           m_CommandBuffer != nullptr && m_Texture != nullptr && m_Sampler != nullptr;
        if (ready)
        {
            GE_INFO("RHI 渲染就绪：{0} / {1}（立方体 {2} 个索引）", m_Device->GetBackendName(),
                    m_Device->GetAdapterName(), m_IndexCount);
        }
        return ready;
    }

    void SandboxLayer::CreateCubeResources()
    {
        // 几何数据来自 Engine 的公共几何模块，绕序由单元测试保证
        const auto vertices = ge::geometry::MakeCubeVertices(kCubeHalfExtent);
        const auto indices = ge::geometry::MakeCubeIndices();

        ge::rhi::BufferDesc vertexDesc;
        vertexDesc.Size = sizeof(ge::geometry::MeshVertex) * vertices.size();
        vertexDesc.Usage = ge::rhi::BufferUsage::Vertex;
        m_VertexBuffer = m_Device->CreateBuffer(vertexDesc, vertices.data());

        ge::rhi::BufferDesc indexDesc;
        indexDesc.Size = sizeof(std::uint32_t) * indices.size();
        indexDesc.Usage = ge::rhi::BufferUsage::Index;
        m_IndexBuffer = m_Device->CreateBuffer(indexDesc, indices.data());
        m_IndexCount = static_cast<std::uint32_t>(indices.size());

        ge::rhi::ShaderDesc shaderDesc;
        shaderDesc.DebugName = "SandboxCube";
        shaderDesc.VertexSource = kCubeVertexShader;
        shaderDesc.FragmentSource = kCubeFragmentShader;
        m_Shader = m_Device->CreateShader(shaderDesc);

        ge::rhi::PipelineDesc pipelineDesc;
        pipelineDesc.Shader = m_Shader;
        pipelineDesc.Layout.Stride = sizeof(ge::geometry::MeshVertex);
        pipelineDesc.Layout.Attributes = {
            {0, 3, static_cast<std::uint32_t>(offsetof(ge::geometry::MeshVertex, Position)), false},
            {1, 3, static_cast<std::uint32_t>(offsetof(ge::geometry::MeshVertex, Normal)), false},
            {2, 2, static_cast<std::uint32_t>(offsetof(ge::geometry::MeshVertex, Uv)), false},
        };
        pipelineDesc.Topology = ge::rhi::PrimitiveTopology::TriangleList;
        pipelineDesc.Cull = ge::rhi::CullMode::Back;
        pipelineDesc.DepthTest = true;
        pipelineDesc.DepthWrite = true;
        pipelineDesc.Blend = ge::rhi::BlendMode::Disabled;
        m_Pipeline = m_Device->CreatePipeline(pipelineDesc);

        m_CommandBuffer = m_Device->CreateCommandBuffer();
    }

    void SandboxLayer::CreateCheckerTexture()
    {
        std::vector<std::uint8_t> pixels(static_cast<std::size_t>(kCheckerSize) * kCheckerSize * 4u);

        const std::uint8_t colorA[3] = {235, 205, 160};
        const std::uint8_t colorB[3] = {58, 96, 150};

        for (std::uint32_t y = 0; y < kCheckerSize; ++y)
        {
            for (std::uint32_t x = 0; x < kCheckerSize; ++x)
            {
                const bool isA = ((x / kCheckerBlockSize) + (y / kCheckerBlockSize)) % 2 == 0;
                const std::uint8_t* color = isA ? colorA : colorB;

                const std::size_t offset = (static_cast<std::size_t>(y) * kCheckerSize + x) * 4u;
                pixels[offset + 0] = color[0];
                pixels[offset + 1] = color[1];
                pixels[offset + 2] = color[2];
                pixels[offset + 3] = 255;
            }
        }

        ge::rhi::TextureDesc textureDesc;
        textureDesc.Width = kCheckerSize;
        textureDesc.Height = kCheckerSize;
        textureDesc.Format = ge::rhi::TextureFormat::RGBA8_SRGB;
        textureDesc.DebugName = "Checkerboard";
        m_Texture = m_Device->CreateTexture(textureDesc, pixels.data());

        ge::rhi::SamplerDesc samplerDesc;
        samplerDesc.MinFilter = ge::rhi::FilterMode::Linear;
        samplerDesc.MagFilter = ge::rhi::FilterMode::Linear;
        samplerDesc.WrapU = ge::rhi::WrapMode::Repeat;
        samplerDesc.WrapV = ge::rhi::WrapMode::Repeat;
        samplerDesc.UseMipmaps = false;
        m_Sampler = m_Device->CreateSampler(samplerDesc);
    }

    void SandboxLayer::RenderFrame(float deltaTime)
    {
        if (!m_Device || !m_CommandBuffer || !m_Pipeline)
        {
            return;
        }

        m_CubeAngleDegrees += deltaTime * 35.0f;

        auto& registry = m_Scene.GetRegistry();
        if (!registry.HasComponent<ge::CameraComponent>(m_CameraEntity))
        {
            return;
        }

        const auto& camera = registry.GetComponent<ge::CameraComponent>(m_CameraEntity).Camera;
        const glm::mat4 view = camera.GetViewMatrix();
        const glm::mat4 projection = camera.GetProjectionMatrix();

        glm::mat4 model(1.0f);
        model = glm::rotate(model, glm::radians(m_CubeAngleDegrees), glm::vec3(0.0f, 1.0f, 0.0f));
        model = glm::rotate(model, glm::radians(18.0f), glm::vec3(1.0f, 0.0f, 0.0f));
        const glm::mat4 mvp = projection * view * model;

        const auto& window = ge::Application::Get().GetWindow();

        ge::rhi::RenderPassDesc pass;
        pass.ViewportSize = {0, 0, window.GetFramebufferWidth(), window.GetFramebufferHeight()};
        pass.ClearColor = {0.07f, 0.08f, 0.10f, 1.0f};

        m_Device->BeginFrame();
        m_CommandBuffer->Begin();
        m_CommandBuffer->BeginRenderPass(pass);

        m_CommandBuffer->SetPipeline(m_Pipeline.get());
        m_CommandBuffer->BindTexture(0, m_Texture.get());
        m_CommandBuffer->BindSampler(0, m_Sampler.get());

        m_CommandBuffer->SetUniform("uMVP", mvp);
        m_CommandBuffer->SetUniform("uModel", model);
        m_CommandBuffer->SetUniform("uTexture", 0);
        m_CommandBuffer->SetUniform("uLightDirection", glm::normalize(glm::vec3(0.45f, 0.8f, 0.55f)));
        m_CommandBuffer->SetUniform("uLightColor", glm::vec3(1.0f, 0.97f, 0.92f));
        m_CommandBuffer->SetUniform("uAmbient", 0.18f);

        m_CommandBuffer->BindVertexBuffer(m_VertexBuffer.get());
        m_CommandBuffer->BindIndexBuffer(m_IndexBuffer.get(), ge::rhi::IndexFormat::UInt32);
        m_CommandBuffer->DrawIndexed(m_IndexCount);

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
        // 存到可执行文件旁的 Saved/ 目录（和商用引擎的 Saved 目录惯例一致），
        // 不依赖 TEMP 环境变量——某些受限环境里 TEMP 不可写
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

        m_CommandBuffer.reset();
        m_Pipeline.reset();
        m_Shader.reset();
        m_Sampler.reset();
        m_Texture.reset();
        m_IndexBuffer.reset();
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

        m_CameraController.OnUpdate(deltaTime);
        UpdateCameraFromController();

        const auto start = std::chrono::high_resolution_clock::now();
        m_Scene.OnUpdate(deltaTime);
        const auto end = std::chrono::high_resolution_clock::now();
        m_LastSceneUpdateMs = std::chrono::duration<double, std::milli>(end - start).count();

        RenderFrame(deltaTime);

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
            const glm::vec3 cameraPosition = m_CameraController.GetPosition();

            GE_INFO("FPS {0:.1f} | 实体 {1} | 场景 {2:.3f} ms/帧 | 摄像机 ({3:.2f}, {4:.2f}, {5:.2f}) | {6}",
                    fps, m_Scene.GetRegistry().GetEntityCount(), m_LastSceneUpdateMs,
                    cameraPosition.x, cameraPosition.y, cameraPosition.z,
                    m_Device ? m_Device->GetBackendName() : "无 RHI");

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
