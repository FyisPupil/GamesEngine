#include "GamesEngine/Renderer/Renderer.h"

#include <chrono>
#include <cstddef>
#include <string>
#include <vector>

#include "GamesEngine/Core/Log.h"
#include "GamesEngine/Scene/Components/CameraComponent.h"
#include "GamesEngine/Scene/Components/MaterialComponent.h"
#include "GamesEngine/Scene/Components/MeshComponent.h"
#include "GamesEngine/Scene/Components/TransformComponent.h"
#include "GamesEngine/Scene/Scene.h"

namespace ge
{
    namespace
    {
        const char* kMeshVertexShader = R"(#version 450 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUv;

uniform mat4 uViewProjection;
uniform mat4 uModel;

out vec3 vWorldNormal;
out vec2 vUv;

void main()
{
    vUv = aUv;
    vWorldNormal = mat3(uModel) * aNormal;
    gl_Position = uViewProjection * uModel * vec4(aPosition, 1.0);
}
)";

        const char* kMeshFragmentShader = R"(#version 450 core
in vec3 vWorldNormal;
in vec2 vUv;

uniform sampler2D uTexture;
uniform vec4 uAlbedo;
uniform vec3 uLightDirection;
uniform vec3 uLightColor;
uniform float uAmbient;

out vec4 FragColor;

void main()
{
    vec3 normal = normalize(vWorldNormal);
    float lambert = max(dot(normal, normalize(uLightDirection)), 0.0);

    vec3 baseColor = uAlbedo.rgb * texture(uTexture, vUv).rgb;
    vec3 color = baseColor * (uAmbient + lambert * uLightColor);

    // 输出到线性 framebuffer，手动做 gamma 编码
    color = pow(color, vec3(1.0 / 2.2));
    FragColor = vec4(color, uAlbedo.a);
}
)";

        double NowMs()
        {
            using namespace std::chrono;
            return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
        }
    }

    Renderer::Renderer(rhi::RHIDevice& device) : m_Device(device)
    {
        m_Valid = InitializePipeline();
        if (m_Valid)
        {
            GE_CORE_INFO("Renderer 初始化完成（默认管线 + 1x1 白色纹理）");
        }
    }

    Renderer::~Renderer() = default;

    bool Renderer::InitializePipeline()
    {
        // 1x1 白色默认纹理：没有被材质覆盖时保持中性
        const std::uint8_t whitePixel[4] = {255, 255, 255, 255};

        rhi::TextureDesc textureDesc;
        textureDesc.Width = 1;
        textureDesc.Height = 1;
        textureDesc.Format = rhi::TextureFormat::RGBA8;
        textureDesc.DebugName = "RendererDefaultWhite";
        m_DefaultTexture = m_Device.CreateTexture(textureDesc, whitePixel);
        if (!m_DefaultTexture)
        {
            GE_CORE_ERROR("Renderer：默认纹理创建失败");
            return false;
        }

        rhi::SamplerDesc samplerDesc;
        samplerDesc.MinFilter = rhi::FilterMode::Linear;
        samplerDesc.MagFilter = rhi::FilterMode::Linear;
        samplerDesc.WrapU = rhi::WrapMode::Repeat;
        samplerDesc.WrapV = rhi::WrapMode::Repeat;
        m_Sampler = m_Device.CreateSampler(samplerDesc);
        if (!m_Sampler)
        {
            GE_CORE_ERROR("Renderer：默认采样器创建失败");
            return false;
        }

        rhi::ShaderDesc shaderDesc;
        shaderDesc.DebugName = "RendererDefaultMesh";
        shaderDesc.VertexSource = kMeshVertexShader;
        shaderDesc.FragmentSource = kMeshFragmentShader;

        m_Shader = m_Device.CreateShader(shaderDesc); // unique_ptr -> shared_ptr（管线需要共享所有权）
        if (!m_Shader || !m_Shader->IsValid())
        {
            GE_CORE_ERROR("Renderer：默认着色器编译失败");
            return false;
        }

        rhi::PipelineDesc pipelineDesc;
        pipelineDesc.Shader = m_Shader;
        pipelineDesc.Layout.Stride = sizeof(geometry::MeshVertex);
        pipelineDesc.Layout.Attributes = {
            {0, 3, static_cast<std::uint32_t>(offsetof(geometry::MeshVertex, Position)), false},
            {1, 3, static_cast<std::uint32_t>(offsetof(geometry::MeshVertex, Normal)), false},
            {2, 2, static_cast<std::uint32_t>(offsetof(geometry::MeshVertex, Uv)), false},
        };
        pipelineDesc.Topology = rhi::PrimitiveTopology::TriangleList;
        pipelineDesc.Cull = rhi::CullMode::Back;
        pipelineDesc.DepthTest = true;
        pipelineDesc.DepthWrite = true;
        pipelineDesc.Blend = rhi::BlendMode::Disabled;

        m_Pipeline = m_Device.CreatePipeline(pipelineDesc);
        if (!m_Pipeline || !m_Pipeline->IsValid())
        {
            GE_CORE_ERROR("Renderer：默认管线创建失败");
            return false;
        }

        m_CommandBuffer = m_Device.CreateCommandBuffer();
        if (!m_CommandBuffer)
        {
            GE_CORE_ERROR("Renderer：命令缓冲创建失败");
            return false;
        }

        return true;
    }

    MeshHandle Renderer::CreateMeshFromGeometry(std::string_view debugName,
                                                const geometry::MeshVertex* vertices,
                                                std::uint32_t vertexCount,
                                                const std::uint32_t* indices,
                                                std::uint32_t indexCount)
    {
        if (vertices == nullptr || indices == nullptr || vertexCount == 0 || indexCount == 0)
        {
            GE_CORE_ERROR("Renderer::CreateMesh：参数非法");
            return kInvalidMeshHandle;
        }

        const std::string name(debugName);
        auto mesh = std::make_unique<GpuMesh>();
        mesh->Name = name;
        mesh->IndexCount = indexCount;
        mesh->VertexCount = vertexCount;

        rhi::BufferDesc vertexDesc;
        vertexDesc.Size = static_cast<std::uint64_t>(sizeof(geometry::MeshVertex)) * vertexCount;
        vertexDesc.Usage = rhi::BufferUsage::Vertex;
        mesh->VertexBuffer = m_Device.CreateBuffer(vertexDesc, vertices);

        rhi::BufferDesc indexDesc;
        indexDesc.Size = static_cast<std::uint64_t>(sizeof(std::uint32_t)) * indexCount;
        indexDesc.Usage = rhi::BufferUsage::Index;
        mesh->IndexBuffer = m_Device.CreateBuffer(indexDesc, indices);

        if (!mesh->VertexBuffer || !mesh->IndexBuffer)
        {
            GE_CORE_ERROR("Renderer::CreateMesh：{0} 的缓冲创建失败", mesh->Name);
            return kInvalidMeshHandle;
        }

        const MeshHandle handle = m_NextMeshHandle++;
        m_MeshesByName[name] = handle;
        m_Meshes.emplace(handle, std::move(mesh));

        GE_CORE_INFO("网格已创建：{0}（句柄 {1}，{2} 顶点 / {3} 索引）", name, handle, vertexCount, indexCount);
        return handle;
    }

    MeshHandle Renderer::FindMesh(std::string_view debugName) const
    {
        const auto found = m_MeshesByName.find(std::string(debugName));
        return found != m_MeshesByName.end() ? found->second : kInvalidMeshHandle;
    }

    void Renderer::DestroyMesh(MeshHandle handle)
    {
        const auto found = m_Meshes.find(handle);
        if (found == m_Meshes.end())
        {
            return;
        }

        m_MeshesByName.erase(found->second->Name);
        m_Meshes.erase(found);
    }

    void Renderer::ClearMeshes()
    {
        m_Meshes.clear();
        m_MeshesByName.clear();
    }

    void Renderer::SetViewportSize(std::uint32_t width, std::uint32_t height)
    {
        m_ViewportWidth = width;
        m_ViewportHeight = height;
    }

    void Renderer::SetDirectionalLight(const glm::vec3& directionToLight, const glm::vec3& color, float ambient)
    {
        m_LightDirection = directionToLight;
        m_LightColor = color;
        m_Ambient = ambient;
    }

    void Renderer::Render(Scene& scene)
    {
        m_Stats = RendererStats{};

        if (!m_Valid)
        {
            return;
        }

        Registry& registry = scene.GetRegistry();

        // ---- 1. 找主摄像机 ----
        const Entity cameraEntity = scene.GetPrimaryCamera();
        if (cameraEntity == NullEntity)
        {
            if (!m_WarnedNoCamera)
            {
                GE_CORE_WARN("Renderer：场景里没有主摄像机，跳过渲染");
                m_WarnedNoCamera = true;
            }
            return;
        }

        const CameraComponent& cameraComponent = registry.GetComponent<CameraComponent>(cameraEntity);
        const PerspectiveCamera& camera = cameraComponent.Camera;
        const glm::mat4 viewProjection = camera.GetViewProjectionMatrix();
        const glm::vec3 cameraPosition = camera.GetPosition();

        // ---- 2. 收集可见网格 ----
        const double collectStart = NowMs();
        m_Queue.Clear();

        auto meshView = registry.View<TransformComponent, MeshComponent>();
        meshView.each([&](Entity entity, TransformComponent& transform, MeshComponent& meshComponent) {
            ++m_Stats.TotalEntities;

            if (!meshComponent.Visible || meshComponent.SourcePath.empty())
            {
                ++m_Stats.Skipped;
                return;
            }

            const auto meshIt = m_MeshesByName.find(meshComponent.SourcePath);
            if (meshIt == m_MeshesByName.end())
            {
                ++m_Stats.Skipped;
                return;
            }

            RenderItem item;
            item.Mesh = meshIt->second;
            item.Material = registry.TryGetComponent<MaterialComponent>(entity);
            item.Model = transform.WorldMatrix;
            item.DistanceToCamera = glm::length(transform.GetWorldPosition() - cameraPosition);
            item.CastShadow = meshComponent.CastShadow;
            m_Queue.Submit(item);
        });

        m_Stats.VisibleMeshes = static_cast<std::uint32_t>(m_Queue.GetCount());
        m_Stats.CollectTimeMs = NowMs() - collectStart;

        // ---- 3. 排序 ----
        const double sortStart = NowMs();
        m_Queue.SortOpaqueFrontToBack();
        m_Stats.SortTimeMs = NowMs() - sortStart;

        // ---- 4. 提交绘制 ----
        const double submitStart = NowMs();

        std::uint32_t viewportWidth = m_ViewportWidth;
        std::uint32_t viewportHeight = m_ViewportHeight;
        if ((viewportWidth == 0 || viewportHeight == 0) && m_Target != nullptr)
        {
            viewportWidth = m_Target->GetWidth();
            viewportHeight = m_Target->GetHeight();
        }

        rhi::RenderPassDesc pass;
        pass.Target = m_Target;
        pass.ClearColor = m_ClearColor;
        pass.ViewportSize = {0, 0, viewportWidth, viewportHeight};

        static const MaterialComponent defaultMaterial;

        m_CommandBuffer->Begin();
        m_CommandBuffer->BeginRenderPass(pass);
        m_CommandBuffer->SetPipeline(m_Pipeline.get());
        m_CommandBuffer->BindTexture(0, m_DefaultTexture.get());
        m_CommandBuffer->BindSampler(0, m_Sampler.get());

        m_CommandBuffer->SetUniform("uViewProjection", viewProjection);
        m_CommandBuffer->SetUniform("uTexture", 0);
        m_CommandBuffer->SetUniform("uLightDirection", glm::normalize(m_LightDirection));
        m_CommandBuffer->SetUniform("uLightColor", m_LightColor);
        m_CommandBuffer->SetUniform("uAmbient", m_Ambient);

        for (const RenderItem& item : m_Queue.GetItems())
        {
            const auto meshIt = m_Meshes.find(item.Mesh);
            if (meshIt == m_Meshes.end())
            {
                continue;
            }
            const GpuMesh& mesh = *meshIt->second;
            const MaterialComponent& material = item.Material != nullptr ? *item.Material : defaultMaterial;

            m_CommandBuffer->SetUniform("uModel", item.Model);
            m_CommandBuffer->SetUniform("uAlbedo", material.Albedo);
            m_CommandBuffer->BindVertexBuffer(mesh.VertexBuffer.get());
            m_CommandBuffer->BindIndexBuffer(mesh.IndexBuffer.get(), rhi::IndexFormat::UInt32);
            m_CommandBuffer->DrawIndexed(mesh.IndexCount);
            ++m_Stats.DrawCalls;
        }

        m_CommandBuffer->EndRenderPass();
        m_CommandBuffer->End();
        m_Stats.SubmitTimeMs = NowMs() - submitStart;
    }
}
