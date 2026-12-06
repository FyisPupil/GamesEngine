#include "GamesEngine/Renderer/Renderer.h"

#include <chrono>
#include <cstddef>
#include <string>
#include <vector>

#include "GamesEngine/Core/Log.h"
#include "GamesEngine/Renderer/LightData.h"
#include "GamesEngine/Renderer/MaterialKey.h"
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
uniform mat4 uNormalMatrix; // 逆转置，处理非均匀缩放

out vec3 vWorldPosition;
out vec3 vWorldNormal;
out vec2 vUv;

void main()
{
    vec4 world = uModel * vec4(aPosition, 1.0);
    vWorldPosition = world.xyz;
    vWorldNormal = mat3(uNormalMatrix) * aNormal;
    vUv = aUv;
    gl_Position = uViewProjection * world;
}
)";

        // Cook-Torrance PBR（GGX 分布 + Smith 几何 + Schlick 菲涅尔）
        const char* kMeshFragmentShader = R"(#version 450 core
const int MAX_LIGHTS = 16;

in vec3 vWorldPosition;
in vec3 vWorldNormal;
in vec2 vUv;

uniform sampler2D uTexture;

// ---- 材质 ----
uniform vec4  uAlbedo;
uniform float uMetallic;
uniform float uRoughness;
uniform float uAmbientOcclusion;
uniform vec3  uEmissive;
uniform float uEmissiveStrength;
uniform vec2  uUvScale;
uniform vec2  uUvOffset;

// ---- 相机 / 环境 ----
uniform vec3  uCameraPosition;
uniform float uAmbient;

// ---- 光源数组（SoA 打包）----
uniform int   uLightCount;
uniform int   uLightTypes[MAX_LIGHTS];
uniform vec3  uLightPositions[MAX_LIGHTS];
uniform vec3  uLightDirections[MAX_LIGHTS];
uniform vec3  uLightColors[MAX_LIGHTS];
uniform float uLightRanges[MAX_LIGHTS];
uniform float uLightInnerCos[MAX_LIGHTS];
uniform float uLightOuterCos[MAX_LIGHTS];

out vec4 FragColor;

const float PI = 3.14159265359;

float DistributionGGX(vec3 N, vec3 H, float roughness)
{
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0);
    float denom = NdotH * NdotH * (a2 - 1.0) + 1.0;
    return a2 / max(PI * denom * denom, 1.0e-6);
}

float GeometrySchlickGGX(float NdotV, float roughness)
{
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / max(NdotV * (1.0 - k) + k, 1.0e-6);
}

float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness)
{
    float NdotV = max(dot(N, V), 0.0);
    float NdotL = max(dot(N, L), 0.0);
    return GeometrySchlickGGX(NdotV, roughness) * GeometrySchlickGGX(NdotL, roughness);
}

vec3 FresnelSchlick(float cosTheta, vec3 F0)
{
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 EvaluateLight(int index, vec3 N, vec3 V, vec3 P, vec3 F0, vec3 albedo, float roughness, float metallic)
{
    vec3 L;
    float attenuation = 1.0;

    if (uLightTypes[index] == 0)
    {
        // 方向光：uLightDirections 是光线传播方向，指向光源要取反
        L = normalize(-uLightDirections[index]);
    }
    else
    {
        vec3 toLight = uLightPositions[index] - P;
        float distance = length(toLight);
        L = toLight / max(distance, 1.0e-4);

        // 平滑的平方反比衰减，并在 range 处截止
        float radius = max(uLightRanges[index], 1.0e-3);
        float ratio = clamp(distance / radius, 0.0, 1.0);
        attenuation = (1.0 - ratio * ratio) / (1.0 + distance * distance);

        if (uLightTypes[index] == 2)
        {
            float cosAngle = dot(-L, normalize(uLightDirections[index]));
            attenuation *= smoothstep(uLightOuterCos[index], uLightInnerCos[index], cosAngle);
        }
    }

    float NdotL = max(dot(N, L), 0.0);
    if (NdotL <= 0.0 || attenuation <= 0.0)
    {
        return vec3(0.0);
    }

    vec3 H = normalize(V + L);
    float NdotV = max(dot(N, V), 1.0e-4);

    float D = DistributionGGX(N, H, roughness);
    float G = GeometrySmith(N, V, L, roughness);
    vec3 F = FresnelSchlick(max(dot(H, V), 0.0), F0);

    vec3 specular = (D * G * F) / max(4.0 * NdotV * NdotL, 1.0e-4);
    vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);

    vec3 radiance = uLightColors[index] * attenuation;
    return (kD * albedo / PI + specular) * radiance * NdotL;
}

void main()
{
    vec2 uv = vUv * uUvScale + uUvOffset;
    vec3 albedo = uAlbedo.rgb * texture(uTexture, uv).rgb;

    float metallic = clamp(uMetallic, 0.0, 1.0);
    float roughness = clamp(uRoughness, 0.05, 1.0);

    vec3 N = normalize(vWorldNormal);
    vec3 V = normalize(uCameraPosition - vWorldPosition);
    vec3 F0 = mix(vec3(0.04), albedo, metallic);

    vec3 Lo = vec3(0.0);
    for (int i = 0; i < uLightCount; ++i)
    {
        Lo += EvaluateLight(i, N, V, vWorldPosition, F0, albedo, roughness, metallic);
    }

    vec3 ambient = albedo * uAmbient * uAmbientOcclusion;
    vec3 color = ambient + Lo + uEmissive * uEmissiveStrength;

    // 线性输出 → gamma 编码（色调映射留给阶段 07 第 3 步）
    color = pow(clamp(color, 0.0, 1.0), vec3(1.0 / 2.2));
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
        m_DefaultMaterialKey = ComputeMaterialKey(m_DefaultMaterial);

        m_Valid = InitializePipeline();
        if (m_Valid)
        {
            GE_CORE_INFO("Renderer 初始化完成（PBR 管线 + 1x1 白色纹理，最多 {0} 个光源）", kMaxRendererLights);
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
        shaderDesc.DebugName = "RendererPBR";
        shaderDesc.VertexSource = kMeshVertexShader;
        shaderDesc.FragmentSource = kMeshFragmentShader;

        m_Shader = m_Device.CreateShader(shaderDesc);
        if (!m_Shader || !m_Shader->IsValid())
        {
            GE_CORE_ERROR("Renderer：PBR 着色器编译失败");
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
            GE_CORE_ERROR("Renderer：PBR 管线创建失败");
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
            GE_CORE_ERROR("Renderer::CreateMesh：{0} 的缓冲创建失败", name);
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

    void Renderer::Render(Scene& scene)
    {
        m_Stats = RendererStats{};

        if (!m_Valid)
        {
            return;
        }

        Registry& registry = scene.GetRegistry();

        // ---- 1. 主摄像机 ----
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

        // ---- 2. 收集光源 ----
        GpuLight lights[kMaxRendererLights];
        const LightPackingResult packing = CollectLights(registry, lights, kMaxRendererLights);
        m_Stats.LightsUsed = packing.Count;
        m_Stats.LightsDropped = packing.Dropped;

        if (packing.Dropped > 0 && !m_WarnedLightOverflow)
        {
            GE_CORE_WARN("Renderer：光源数量超过 {0}，已丢弃 {1} 个（后续换光源裁剪/分帧）",
                         kMaxRendererLights, packing.Dropped);
            m_WarnedLightOverflow = true;
        }

        // ---- 3. 收集可见网格 ----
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

            const MaterialComponent* material = registry.TryGetComponent<MaterialComponent>(entity);

            RenderItem item;
            item.Mesh = meshIt->second;
            item.Material = material;
            item.MaterialKey = material != nullptr ? ComputeMaterialKey(*material) : m_DefaultMaterialKey;
            item.Model = transform.WorldMatrix;
            item.DistanceToCamera = glm::length(transform.GetWorldPosition() - cameraPosition);
            item.CastShadow = meshComponent.CastShadow;
            m_Queue.Submit(item);
        });

        m_Stats.VisibleMeshes = static_cast<std::uint32_t>(m_Queue.GetCount());
        m_Stats.CollectTimeMs = NowMs() - collectStart;

        // ---- 4. 分桶排序 ----
        const double sortStart = NowMs();
        m_Queue.SortOpaqueByMaterial();
        m_Stats.SortTimeMs = NowMs() - sortStart;

        // ---- 5. 提交 ----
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

        m_CommandBuffer->Begin();
        m_CommandBuffer->BeginRenderPass(pass);
        m_CommandBuffer->SetPipeline(m_Pipeline.get());
        m_CommandBuffer->BindTexture(0, m_DefaultTexture.get());
        m_CommandBuffer->BindSampler(0, m_Sampler.get());

        // 相机与环境
        m_CommandBuffer->SetUniform("uViewProjection", viewProjection);
        m_CommandBuffer->SetUniform("uCameraPosition", cameraPosition);
        m_CommandBuffer->SetUniform("uTexture", 0);
        m_CommandBuffer->SetUniform("uAmbient", m_Ambient);

        // 光源数组（SoA 打包后一次性上传）
        if (packing.Count > 0)
        {
            glm::vec3 positions[kMaxRendererLights];
            glm::vec3 directions[kMaxRendererLights];
            glm::vec3 colors[kMaxRendererLights];
            float ranges[kMaxRendererLights];
            float innerCos[kMaxRendererLights];
            float outerCos[kMaxRendererLights];
            int types[kMaxRendererLights];

            for (std::uint32_t i = 0; i < packing.Count; ++i)
            {
                positions[i] = lights[i].Position;
                directions[i] = lights[i].Direction;
                colors[i] = lights[i].Color;
                ranges[i] = lights[i].Range;
                innerCos[i] = lights[i].InnerCos;
                outerCos[i] = lights[i].OuterCos;
                types[i] = static_cast<int>(lights[i].Type);
            }

            m_CommandBuffer->SetUniform("uLightCount", static_cast<int>(packing.Count));
            m_CommandBuffer->SetUniformArray("uLightTypes", types, packing.Count);
            m_CommandBuffer->SetUniformArray("uLightPositions", positions, packing.Count);
            m_CommandBuffer->SetUniformArray("uLightDirections", directions, packing.Count);
            m_CommandBuffer->SetUniformArray("uLightColors", colors, packing.Count);
            m_CommandBuffer->SetUniformArray("uLightRanges", ranges, packing.Count);
            m_CommandBuffer->SetUniformArray("uLightInnerCos", innerCos, packing.Count);
            m_CommandBuffer->SetUniformArray("uLightOuterCos", outerCos, packing.Count);
        }
        else
        {
            m_CommandBuffer->SetUniform("uLightCount", 0);
        }

        // 逐实体提交：同材质只上传一次材质 uniform，同网格只绑定一次缓冲
        std::uint64_t lastMaterialKey = 0;
        MeshHandle lastMesh = kInvalidMeshHandle;
        bool hasMaterial = false;
        bool hasMesh = false;

        for (const RenderItem& item : m_Queue.GetItems())
        {
            const auto meshIt = m_Meshes.find(item.Mesh);
            if (meshIt == m_Meshes.end())
            {
                continue;
            }
            const GpuMesh& mesh = *meshIt->second;

            if (!hasMaterial || item.MaterialKey != lastMaterialKey)
            {
                const MaterialComponent& material = item.Material != nullptr ? *item.Material : m_DefaultMaterial;
                m_CommandBuffer->SetUniform("uAlbedo", material.Albedo);
                m_CommandBuffer->SetUniform("uMetallic", material.Metallic);
                m_CommandBuffer->SetUniform("uRoughness", material.Roughness);
                m_CommandBuffer->SetUniform("uAmbientOcclusion", material.AmbientOcclusion);
                m_CommandBuffer->SetUniform("uEmissive", material.Emissive);
                m_CommandBuffer->SetUniform("uEmissiveStrength", material.EmissiveStrength);
                m_CommandBuffer->SetUniform("uUvScale", material.UvScale);
                m_CommandBuffer->SetUniform("uUvOffset", material.UvOffset);

                lastMaterialKey = item.MaterialKey;
                hasMaterial = true;
                ++m_Stats.MaterialSwitches;
            }

            if (!hasMesh || item.Mesh != lastMesh)
            {
                m_CommandBuffer->BindVertexBuffer(mesh.VertexBuffer.get());
                m_CommandBuffer->BindIndexBuffer(mesh.IndexBuffer.get(), rhi::IndexFormat::UInt32);
                lastMesh = item.Mesh;
                hasMesh = true;
                ++m_Stats.MeshSwitches;
            }

            const glm::mat4 normalMatrix(glm::transpose(glm::inverse(glm::mat3(item.Model))));
            m_CommandBuffer->SetUniform("uModel", item.Model);
            m_CommandBuffer->SetUniform("uNormalMatrix", normalMatrix);
            m_CommandBuffer->DrawIndexed(mesh.IndexCount);
            ++m_Stats.DrawCalls;
        }

        m_CommandBuffer->EndRenderPass();
        m_CommandBuffer->End();
        m_Stats.SubmitTimeMs = NowMs() - submitStart;
    }
}
