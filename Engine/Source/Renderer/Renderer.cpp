#include "GamesEngine/Renderer/Renderer.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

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
        // ---------------------------------------------------------------- PBR
        const char* kMeshVertexShader = R"(#version 450 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUv;

// 每实例数据：4x vec4 组成模型矩阵（按列存）
layout(location = 3) in vec4 aInstanceRow0;
layout(location = 4) in vec4 aInstanceRow1;
layout(location = 5) in vec4 aInstanceRow2;
layout(location = 6) in vec4 aInstanceRow3;

uniform mat4 uViewProjection;

out vec3 vWorldPosition;
out vec3 vWorldNormal;
out vec2 vUv;

void main()
{
    mat4 model = mat4(aInstanceRow0, aInstanceRow1, aInstanceRow2, aInstanceRow3);
    vec4 world = model * vec4(aPosition, 1.0);

    vWorldPosition = world.xyz;
    // 逆转置处理非均匀缩放
    vWorldNormal = transpose(inverse(mat3(model))) * aNormal;
    vUv = aUv;
    gl_Position = uViewProjection * world;
}
)";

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

// ---- 方向光阴影 ----
uniform sampler2D uShadowMap;
uniform mat4      uLightSpaceMatrix;
uniform int       uShadowEnabled;
uniform float     uShadowBias;
uniform vec2      uShadowTexelSize;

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

// 3x3 PCF：软阴影边缘，同时缓解低分辨率阴影贴图的锯齿
float ComputeShadow(vec3 worldPosition, vec3 N, vec3 L)
{
    if (uShadowEnabled == 0)
    {
        return 1.0;
    }

    vec4 lightSpace = uLightSpaceMatrix * vec4(worldPosition + N * 0.03, 1.0);
    vec3 proj = lightSpace.xyz / lightSpace.w;
    proj = proj * 0.5 + 0.5;

    if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0 || proj.z > 1.0)
    {
        return 1.0; // 阴影贴图范围外不做遮挡
    }

    // 斜面自阴影偏移：掠射角越大偏移越大
    float bias = max(uShadowBias * (1.0 - dot(N, L)), uShadowBias * 0.2);

    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            float closestDepth = texture(uShadowMap, proj.xy + vec2(x, y) * uShadowTexelSize).r;
            shadow += (proj.z - bias > closestDepth) ? 0.0 : 1.0;
        }
    }
    return shadow / 9.0;
}

vec3 EvaluateLight(int index, vec3 N, vec3 V, vec3 P, vec3 F0, vec3 albedo, float roughness, float metallic)
{
    vec3 L;
    float attenuation = 1.0;

    if (uLightTypes[index] == 0)
    {
        L = normalize(-uLightDirections[index]);
    }
    else
    {
        vec3 toLight = uLightPositions[index] - P;
        float distance = length(toLight);
        L = toLight / max(distance, 1.0e-4);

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
        vec3 L = (uLightTypes[i] == 0) ? normalize(-uLightDirections[i]) : normalize(uLightPositions[i] - vWorldPosition);
        float visibility = (uLightTypes[i] == 0) ? ComputeShadow(vWorldPosition, N, L) : 1.0;
        Lo += EvaluateLight(i, N, V, vWorldPosition, F0, albedo, roughness, metallic) * visibility;
    }

    vec3 ambient = albedo * uAmbient * uAmbientOcclusion;
    vec3 color = ambient + Lo + uEmissive * uEmissiveStrength;

    // 输出线性 HDR，色调映射与 gamma 由后处理 Pass 负责
    FragColor = vec4(color, uAlbedo.a);
}
)";

        // ------------------------------------------------------------ 阴影
        const char* kShadowVertexShader = R"(#version 450 core
layout(location = 0) in vec3 aPosition;

layout(location = 3) in vec4 aInstanceRow0;
layout(location = 4) in vec4 aInstanceRow1;
layout(location = 5) in vec4 aInstanceRow2;
layout(location = 6) in vec4 aInstanceRow3;

uniform mat4 uLightViewProjection;

void main()
{
    mat4 model = mat4(aInstanceRow0, aInstanceRow1, aInstanceRow2, aInstanceRow3);
    gl_Position = uLightViewProjection * model * vec4(aPosition, 1.0);
}
)";

        const char* kShadowFragmentShader = R"(#version 450 core
void main()
{
    // 深度只写不读，颜色输出没有意义（目标没有颜色附件）
}
)";

        // ------------------------------------------------- 色调映射（后处理）
        const char* kTonemapVertexShader = R"(#version 450 core
layout(location = 0) in vec3 aPosition;

out vec2 vUv;

void main()
{
    vUv = aPosition.xy * 0.5 + 0.5;
    gl_Position = vec4(aPosition, 1.0);
}
)";

        const char* kTonemapFragmentShader = R"(#version 450 core
in vec2 vUv;

uniform sampler2D uHdrColor;
uniform float uExposure;

out vec4 FragColor;

// ACES filmic（Narkowicz 近似）
vec3 ACESFilm(vec3 x)
{
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main()
{
    vec3 hdr = texture(uHdrColor, vUv).rgb * uExposure;
    vec3 mapped = ACESFilm(hdr);
    mapped = pow(mapped, vec3(1.0 / 2.2)); // gamma 编码
    FragColor = vec4(mapped, 1.0);
}
)";

        const float kFullscreenTriangleVertices[9] = {
            -1.0f, -1.0f, 0.0f,
            3.0f, -1.0f, 0.0f,
            -1.0f, 3.0f, 0.0f,
        };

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
            GE_CORE_INFO("Renderer 初始化完成（PBR + 阴影 {0}x{0} + HDR/ACES，最多 {1} 个光源）", m_ShadowMapSize,
                         kMaxRendererLights);
        }
    }

    Renderer::~Renderer() = default;

    bool Renderer::InitializePipeline()
    {
        // 1x1 白色默认纹理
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

        rhi::SamplerDesc clampSamplerDesc;
        clampSamplerDesc.MinFilter = rhi::FilterMode::Linear;
        clampSamplerDesc.MagFilter = rhi::FilterMode::Linear;
        clampSamplerDesc.WrapU = rhi::WrapMode::ClampToEdge;
        clampSamplerDesc.WrapV = rhi::WrapMode::ClampToEdge;
        m_LinearClampSampler = m_Device.CreateSampler(clampSamplerDesc);

        if (!m_Sampler || !m_LinearClampSampler)
        {
            GE_CORE_ERROR("Renderer：采样器创建失败");
            return false;
        }

        // ---- PBR 管线 ----
        rhi::ShaderDesc pbrDesc;
        pbrDesc.DebugName = "RendererPBR";
        pbrDesc.VertexSource = kMeshVertexShader;
        pbrDesc.FragmentSource = kMeshFragmentShader;
        m_Shader = m_Device.CreateShader(pbrDesc);
        if (!m_Shader || !m_Shader->IsValid())
        {
            GE_CORE_ERROR("Renderer：PBR 着色器编译失败");
            return false;
        }

        rhi::PipelineDesc pipelineDesc;
        pipelineDesc.Shader = m_Shader;
        pipelineDesc.Layout.Stride = sizeof(geometry::MeshVertex);
        pipelineDesc.Layout.InstanceStride = 16 * sizeof(float); // 4x vec4 模型矩阵
        pipelineDesc.Layout.Attributes = {
            {0, 3, static_cast<std::uint32_t>(offsetof(geometry::MeshVertex, Position)), false, 0, false},
            {1, 3, static_cast<std::uint32_t>(offsetof(geometry::MeshVertex, Normal)), false, 0, false},
            {2, 2, static_cast<std::uint32_t>(offsetof(geometry::MeshVertex, Uv)), false, 0, false},
            // 每实例一列模型矩阵
            {3, 4, 0, false, 1, true},
            {4, 4, 4 * sizeof(float), false, 1, true},
            {5, 4, 8 * sizeof(float), false, 1, true},
            {6, 4, 12 * sizeof(float), false, 1, true},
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

        if (!CreateShadowResources(m_ShadowMapSize))
        {
            return false;
        }
        if (!CreateTonemapResources())
        {
            return false;
        }

        return true;
    }

    bool Renderer::CreateShadowResources(std::uint32_t size)
    {
        m_ShadowMapSize = size;
        m_ShadowTarget.reset();
        m_ShadowPipeline.reset();

        rhi::FramebufferDesc shadowDesc;
        shadowDesc.Width = size;
        shadowDesc.Height = size;
        shadowDesc.HasColor = false;      // 只有深度
        shadowDesc.HasDepth = true;
        shadowDesc.SampleableDepth = true; // 深度必须是纹理才能采样
        shadowDesc.DebugName = "ShadowMap";

        m_ShadowTarget = m_Device.CreateFramebuffer(shadowDesc);
        if (!m_ShadowTarget || !m_ShadowTarget->IsValid())
        {
            GE_CORE_ERROR("Renderer：阴影贴图创建失败（{0}x{0}）", size);
            return false;
        }

        rhi::SamplerDesc shadowSamplerDesc;
        shadowSamplerDesc.MinFilter = rhi::FilterMode::Nearest;
        shadowSamplerDesc.MagFilter = rhi::FilterMode::Nearest;
        shadowSamplerDesc.WrapU = rhi::WrapMode::ClampToEdge;
        shadowSamplerDesc.WrapV = rhi::WrapMode::ClampToEdge;
        m_ShadowSampler = m_Device.CreateSampler(shadowSamplerDesc);
        if (!m_ShadowSampler)
        {
            GE_CORE_ERROR("Renderer：阴影采样器创建失败");
            return false;
        }

        rhi::ShaderDesc shadowShaderDesc;
        shadowShaderDesc.DebugName = "ShadowDepth";
        shadowShaderDesc.VertexSource = kShadowVertexShader;
        shadowShaderDesc.FragmentSource = kShadowFragmentShader;
        m_ShadowShader = m_Device.CreateShader(shadowShaderDesc);
        if (!m_ShadowShader || !m_ShadowShader->IsValid())
        {
            GE_CORE_ERROR("Renderer：阴影着色器编译失败");
            return false;
        }

        rhi::PipelineDesc shadowPipelineDesc;
        shadowPipelineDesc.Shader = m_ShadowShader;
        shadowPipelineDesc.Layout.Stride = sizeof(geometry::MeshVertex);
        shadowPipelineDesc.Layout.InstanceStride = 16 * sizeof(float);
        shadowPipelineDesc.Layout.Attributes = {
            {0, 3, static_cast<std::uint32_t>(offsetof(geometry::MeshVertex, Position)), false, 0, false},
            {3, 4, 0, false, 1, true},
            {4, 4, 4 * sizeof(float), false, 1, true},
            {5, 4, 8 * sizeof(float), false, 1, true},
            {6, 4, 12 * sizeof(float), false, 1, true},
        };
        shadowPipelineDesc.Topology = rhi::PrimitiveTopology::TriangleList;
        shadowPipelineDesc.Cull = rhi::CullMode::Back;
        shadowPipelineDesc.DepthTest = true;
        shadowPipelineDesc.DepthWrite = true;
        shadowPipelineDesc.Blend = rhi::BlendMode::Disabled;

        m_ShadowPipeline = m_Device.CreatePipeline(shadowPipelineDesc);
        if (!m_ShadowPipeline || !m_ShadowPipeline->IsValid())
        {
            GE_CORE_ERROR("Renderer：阴影管线创建失败");
            return false;
        }

        return true;
    }

    bool Renderer::CreateTonemapResources()
    {
        rhi::ShaderDesc shaderDesc;
        shaderDesc.DebugName = "Tonemap";
        shaderDesc.VertexSource = kTonemapVertexShader;
        shaderDesc.FragmentSource = kTonemapFragmentShader;
        m_TonemapShader = m_Device.CreateShader(shaderDesc);
        if (!m_TonemapShader || !m_TonemapShader->IsValid())
        {
            GE_CORE_ERROR("Renderer：色调映射着色器编译失败");
            return false;
        }

        rhi::PipelineDesc pipelineDesc;
        pipelineDesc.Shader = m_TonemapShader;
        pipelineDesc.Layout.Stride = 3 * sizeof(float);
        pipelineDesc.Layout.Attributes = {{0, 3, 0, false}};
        pipelineDesc.Topology = rhi::PrimitiveTopology::TriangleList;
        pipelineDesc.Cull = rhi::CullMode::None;
        pipelineDesc.DepthTest = false;
        pipelineDesc.DepthWrite = false;
        pipelineDesc.Blend = rhi::BlendMode::Disabled;

        m_TonemapPipeline = m_Device.CreatePipeline(pipelineDesc);
        if (!m_TonemapPipeline || !m_TonemapPipeline->IsValid())
        {
            GE_CORE_ERROR("Renderer：色调映射管线创建失败");
            return false;
        }

        rhi::BufferDesc bufferDesc;
        bufferDesc.Size = sizeof(kFullscreenTriangleVertices);
        bufferDesc.Usage = rhi::BufferUsage::Vertex;
        bufferDesc.DebugName = "FullscreenTriangle";
        m_FullscreenTriangle = m_Device.CreateBuffer(bufferDesc, kFullscreenTriangleVertices);
        if (!m_FullscreenTriangle)
        {
            GE_CORE_ERROR("Renderer：全屏三角形缓冲创建失败");
            return false;
        }

        return true;
    }

    void Renderer::SetShadowMapSize(std::uint32_t size)
    {
        const std::uint32_t clamped = size < 256 ? 256 : (size > 4096 ? 4096 : size);
        if (clamped == m_ShadowMapSize && m_ShadowTarget)
        {
            return;
        }
        CreateShadowResources(clamped);
    }

    bool Renderer::EnsureHdrTarget(std::uint32_t width, std::uint32_t height)
    {
        if (m_HdrTarget && m_HdrWidth == width && m_HdrHeight == height)
        {
            return true;
        }

        rhi::FramebufferDesc desc;
        desc.Width = width;
        desc.Height = height;
        desc.HasColor = true;
        desc.HasDepth = true;
        desc.ColorFormat = rhi::TextureFormat::RGBA16F;
        desc.SampleableDepth = false;
        desc.DebugName = "HdrTarget";

        m_HdrTarget = m_Device.CreateFramebuffer(desc);
        if (!m_HdrTarget || !m_HdrTarget->IsValid())
        {
            GE_CORE_ERROR("Renderer：HDR 渲染目标创建失败（{0}x{1}）", width, height);
            m_HdrTarget.reset();
            return false;
        }

        m_HdrWidth = width;
        m_HdrHeight = height;
        return true;
    }

    glm::mat4 Renderer::ComputeLightSpaceMatrix(const std::vector<RenderItem>& items, const glm::vec3& lightDirection) const
    {
        // 用待绘制物体的包围盒决定正交投影范围，避免固定尺寸导致精度浪费
        glm::vec3 boundsMin(std::numeric_limits<float>::max());
        glm::vec3 boundsMax(-std::numeric_limits<float>::max());

        for (const RenderItem& item : items)
        {
            const glm::vec3 position(item.Model[3]);
            boundsMin = glm::min(boundsMin, position);
            boundsMax = glm::max(boundsMax, position);
        }

        if (items.empty())
        {
            boundsMin = glm::vec3(-5.0f);
            boundsMax = glm::vec3(5.0f);
        }

        const glm::vec3 center = (boundsMin + boundsMax) * 0.5f;
        float radius = glm::length(boundsMax - boundsMin) * 0.5f + 2.0f;
        radius = glm::max(radius, 1.0f);

        const glm::vec3 direction = glm::length(lightDirection) > 1.0e-6f ? glm::normalize(lightDirection)
                                                                         : glm::vec3(0.0f, -1.0f, 0.0f);
        // 光源沿方向的反方向往后退，构造正交相机
        const glm::vec3 eye = center - direction * (radius * 2.0f);
        const glm::vec3 up = std::abs(direction.y) > 0.99f ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);

        const glm::mat4 view = glm::lookAt(eye, center, up);
        const glm::mat4 projection = glm::ortho(-radius, radius, -radius, radius, 0.05f, radius * 4.0f + 1.0f);
        return projection * view;
    }

    void Renderer::BuildBatches(const std::vector<RenderItem>& items)
    {
        m_Batches.clear();
        m_InstanceScratch.resize(items.size() * 16u);

        // 实例矩阵：按队列顺序连续存放，批次的 FirstInstance 直接作为偏移
        for (std::size_t i = 0; i < items.size(); ++i)
        {
            const float* source = glm::value_ptr(items[i].Model);
            std::copy(source, source + 16, m_InstanceScratch.begin() + static_cast<std::ptrdiff_t>(i * 16u));
        }

        // 划分批次：队列已按「材质键 → 网格 → 距离」排序，连续且键相同的即为一个批次
        std::size_t index = 0;
        while (index < items.size())
        {
            Batch batch;
            batch.MaterialKey = items[index].MaterialKey;
            batch.Mesh = items[index].Mesh;
            batch.FirstInstance = static_cast<std::uint32_t>(index);

            std::size_t count = 1;
            while (index + count < items.size() && items[index + count].MaterialKey == batch.MaterialKey &&
                   items[index + count].Mesh == batch.Mesh)
            {
                ++count;
            }

            batch.InstanceCount = static_cast<std::uint32_t>(count);
            m_Batches.push_back(batch);
            index += count;
        }
    }

    bool Renderer::EnsureInstanceBuffer(std::uint32_t instanceCount)
    {
        if (instanceCount == 0)
        {
            return false;
        }
        if (m_InstanceBuffer && instanceCount <= m_InstanceCapacity)
        {
            return true;
        }

        std::uint32_t capacity = m_InstanceCapacity > 0 ? m_InstanceCapacity * 2u : 256u;
        while (capacity < instanceCount)
        {
            capacity *= 2u;
        }

        rhi::BufferDesc desc;
        desc.Size = static_cast<std::uint64_t>(capacity) * 16u * sizeof(float);
        desc.Usage = rhi::BufferUsage::Vertex;
        desc.Dynamic = true; // 每帧重写
        desc.DebugName = "InstanceMatrices";

        auto buffer = m_Device.CreateBuffer(desc, nullptr);
        if (!buffer)
        {
            GE_CORE_ERROR("Renderer：实例缓冲创建失败（容量 {0}）", capacity);
            return false;
        }

        m_InstanceBuffer = std::move(buffer);
        m_InstanceCapacity = capacity;
        GE_CORE_INFO("实例缓冲已分配：{0} 个实例（{1} KB）", capacity,
                     static_cast<std::uint64_t>(capacity) * 16u * sizeof(float) / 1024u);
        return true;
    }

    void Renderer::RenderShadowPass(const std::vector<RenderItem>& items)
    {
        if (!m_ShadowsEnabled || !m_ShadowTarget || !m_ShadowPipeline)
        {
            return;
        }

        rhi::RenderPassDesc pass;
        pass.Target = m_ShadowTarget.get();
        pass.ClearColorEnabled = false;
        pass.ClearDepthEnabled = true;
        pass.ViewportSize = {0, 0, m_ShadowMapSize, m_ShadowMapSize};

        m_CommandBuffer->Begin();
        m_CommandBuffer->BeginRenderPass(pass);
        m_CommandBuffer->SetPipeline(m_ShadowPipeline.get());
        m_CommandBuffer->SetUniform("uLightViewProjection", m_LightViewProjection);

        // 阴影 Pass 同样用实例化：队列已按网格聚在一起，把连续的同网格投影物体合成一次绘制
        if (m_InstanceBuffer && m_InstanceCapacity >= items.size())
        {
            std::size_t index = 0;
            while (index < items.size())
            {
                if (!items[index].CastShadow)
                {
                    ++index;
                    continue;
                }

                const auto meshIt = m_Meshes.find(items[index].Mesh);
                if (meshIt == m_Meshes.end())
                {
                    ++index;
                    continue;
                }

                std::size_t count = 1;
                while (index + count < items.size() && items[index + count].CastShadow &&
                       items[index + count].Mesh == items[index].Mesh)
                {
                    ++count;
                }

                const GpuMesh& mesh = *meshIt->second;
                m_CommandBuffer->BindVertexBuffer(mesh.VertexBuffer.get());
                m_CommandBuffer->BindIndexBuffer(mesh.IndexBuffer.get(), rhi::IndexFormat::UInt32);
                m_CommandBuffer->BindInstanceBuffer(m_InstanceBuffer.get(),
                                                    static_cast<std::uint32_t>(index) * 16u * sizeof(float));
                m_CommandBuffer->DrawIndexedInstanced(static_cast<std::uint32_t>(count), mesh.IndexCount);
                ++m_Stats.ShadowDrawCalls;

                index += count;
            }
        }
        else
        {
            // 实例缓冲不可用时退化为逐实体绘制
            for (const RenderItem& item : items)
            {
                if (!item.CastShadow)
                {
                    continue;
                }

                const auto meshIt = m_Meshes.find(item.Mesh);
                if (meshIt == m_Meshes.end())
                {
                    continue;
                }
                const GpuMesh& mesh = *meshIt->second;
                m_CommandBuffer->BindVertexBuffer(mesh.VertexBuffer.get());
                m_CommandBuffer->BindIndexBuffer(mesh.IndexBuffer.get(), rhi::IndexFormat::UInt32);
                m_CommandBuffer->SetUniform("uModel", item.Model);
                m_CommandBuffer->DrawIndexed(mesh.IndexCount);
                ++m_Stats.ShadowDrawCalls;
            }
        }

        m_CommandBuffer->EndRenderPass();
        m_CommandBuffer->End();
    }

    void Renderer::RenderTonemapPass()
    {
        if (!m_HdrTarget || !m_TonemapPipeline)
        {
            return;
        }

        rhi::RHITexture* hdrColor = m_HdrTarget->GetColorAttachment();
        if (hdrColor == nullptr)
        {
            return;
        }

        std::uint32_t viewportWidth = m_ViewportWidth;
        std::uint32_t viewportHeight = m_ViewportHeight;
        if ((viewportWidth == 0 || viewportHeight == 0) && m_Target != nullptr)
        {
            viewportWidth = m_Target->GetWidth();
            viewportHeight = m_Target->GetHeight();
        }

        rhi::RenderPassDesc pass;
        pass.Target = m_Target;
        pass.ClearColorEnabled = false; // 全屏三角形覆盖整个目标
        pass.ClearDepthEnabled = false;
        pass.ViewportSize = {0, 0, viewportWidth, viewportHeight};

        m_CommandBuffer->Begin();
        m_CommandBuffer->BeginRenderPass(pass);
        m_CommandBuffer->SetPipeline(m_TonemapPipeline.get());
        m_CommandBuffer->BindTexture(0, hdrColor);
        m_CommandBuffer->BindSampler(0, m_LinearClampSampler.get());
        m_CommandBuffer->SetUniform("uHdrColor", 0);
        m_CommandBuffer->SetUniform("uExposure", m_Exposure);
        m_CommandBuffer->BindVertexBuffer(m_FullscreenTriangle.get());
        m_CommandBuffer->Draw(3);
        m_CommandBuffer->EndRenderPass();
        m_CommandBuffer->End();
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
            GE_CORE_WARN("Renderer：光源数量超过 {0}，已丢弃 {1} 个", kMaxRendererLights, packing.Dropped);
            m_WarnedLightOverflow = true;
        }

        // 只有方向光参与阴影
        bool hasDirectionalLight = false;
        glm::vec3 directionalDirection(0.0f, -1.0f, 0.0f);
        for (std::uint32_t i = 0; i < packing.Count; ++i)
        {
            if (lights[i].Type == GpuLightType::Directional)
            {
                hasDirectionalLight = true;
                directionalDirection = lights[i].Direction;
                break;
            }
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

        const std::vector<RenderItem>& items = m_Queue.GetItems();

        // ---- 5. 划分批次 + 准备实例数据（整帧一次性上传）----
        BuildBatches(items);
        if (!items.empty() && EnsureInstanceBuffer(static_cast<std::uint32_t>(items.size())))
        {
            m_InstanceBuffer->Update(m_InstanceScratch.data(),
                                     static_cast<std::uint64_t>(items.size()) * 16u * sizeof(float), 0);
        }
        m_Stats.Batches = static_cast<std::uint32_t>(m_Batches.size());
        m_Stats.Instances = static_cast<std::uint32_t>(items.size());

        // ---- 6. 阴影 Pass ----
        const double shadowStart = NowMs();
        if (m_ShadowsEnabled && hasDirectionalLight && !items.empty())
        {
            m_LightViewProjection = ComputeLightSpaceMatrix(items, directionalDirection);
            RenderShadowPass(items);
        }
        m_Stats.ShadowTimeMs = NowMs() - shadowStart;

        // ---- 6. 主 Pass（HDR）----
        std::uint32_t viewportWidth = m_ViewportWidth;
        std::uint32_t viewportHeight = m_ViewportHeight;
        if ((viewportWidth == 0 || viewportHeight == 0) && m_Target != nullptr)
        {
            viewportWidth = m_Target->GetWidth();
            viewportHeight = m_Target->GetHeight();
        }
        if (viewportWidth == 0 || viewportHeight == 0)
        {
            viewportWidth = 1280;
            viewportHeight = 720;
        }

        const bool hdrReady = EnsureHdrTarget(viewportWidth, viewportHeight);
        const double submitStart = NowMs();

        rhi::RHIFramebuffer* sceneTarget = hdrReady ? m_HdrTarget.get() : m_Target;

        rhi::RenderPassDesc pass;
        pass.Target = sceneTarget;
        pass.ClearColor = m_ClearColor;
        pass.ViewportSize = {0, 0, viewportWidth, viewportHeight};

        m_CommandBuffer->Begin();
        m_CommandBuffer->BeginRenderPass(pass);
        m_CommandBuffer->SetPipeline(m_Pipeline.get());
        m_CommandBuffer->BindTexture(0, m_DefaultTexture.get());
        m_CommandBuffer->BindSampler(0, m_Sampler.get());

        // 阴影贴图绑定到 1 号槽
        if (hdrReady && m_ShadowsEnabled && hasDirectionalLight && m_ShadowTarget != nullptr)
        {
            if (rhi::RHITexture* shadowTexture = m_ShadowTarget->GetDepthAttachment())
            {
                m_CommandBuffer->BindTexture(1, shadowTexture);
                m_CommandBuffer->BindSampler(1, m_ShadowSampler.get());
                m_CommandBuffer->SetUniform("uShadowMap", 1);
                m_CommandBuffer->SetUniform("uLightSpaceMatrix", m_LightViewProjection);
                m_CommandBuffer->SetUniform("uShadowEnabled", 1);
                m_CommandBuffer->SetUniform("uShadowBias", 0.0035f);
                m_CommandBuffer->SetUniform("uShadowTexelSize",
                                            glm::vec2(1.0f / static_cast<float>(m_ShadowMapSize),
                                                      1.0f / static_cast<float>(m_ShadowMapSize)));
            }
        }
        else
        {
            m_CommandBuffer->SetUniform("uShadowEnabled", 0);
        }

        // 相机与环境
        m_CommandBuffer->SetUniform("uViewProjection", viewProjection);
        m_CommandBuffer->SetUniform("uCameraPosition", cameraPosition);
        m_CommandBuffer->SetUniform("uTexture", 0);
        m_CommandBuffer->SetUniform("uAmbient", m_Ambient);

        // 光源数组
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

        // 绘制：开启实例化时每个批次一次 DrawCall；关闭时回退到逐实体
        if (m_InstancingEnabled)
        {
            for (const Batch& batch : m_Batches)
            {
                const auto meshIt = m_Meshes.find(batch.Mesh);
                if (meshIt == m_Meshes.end())
                {
                    continue;
                }
                const GpuMesh& mesh = *meshIt->second;
                const RenderItem& first = items[batch.FirstInstance];
                const MaterialComponent& material = first.Material != nullptr ? *first.Material : m_DefaultMaterial;

                m_CommandBuffer->SetUniform("uAlbedo", material.Albedo);
                m_CommandBuffer->SetUniform("uMetallic", material.Metallic);
                m_CommandBuffer->SetUniform("uRoughness", material.Roughness);
                m_CommandBuffer->SetUniform("uAmbientOcclusion", material.AmbientOcclusion);
                m_CommandBuffer->SetUniform("uEmissive", material.Emissive);
                m_CommandBuffer->SetUniform("uEmissiveStrength", material.EmissiveStrength);
                m_CommandBuffer->SetUniform("uUvScale", material.UvScale);
                m_CommandBuffer->SetUniform("uUvOffset", material.UvOffset);
                ++m_Stats.MaterialSwitches;

                m_CommandBuffer->BindVertexBuffer(mesh.VertexBuffer.get());
                m_CommandBuffer->BindIndexBuffer(mesh.IndexBuffer.get(), rhi::IndexFormat::UInt32);
                m_CommandBuffer->BindInstanceBuffer(m_InstanceBuffer.get(), batch.FirstInstance * 16u * sizeof(float));
                ++m_Stats.MeshSwitches;

                m_CommandBuffer->DrawIndexedInstanced(batch.InstanceCount, mesh.IndexCount);
                ++m_Stats.DrawCalls;
            }
        }
        else
        {
            std::uint64_t lastMaterialKey = 0;
            MeshHandle lastMesh = kInvalidMeshHandle;
            bool hasMaterial = false;
            bool hasMesh = false;

            for (std::size_t i = 0; i < items.size(); ++i)
            {
                const RenderItem& item = items[i];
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

                m_CommandBuffer->BindInstanceBuffer(m_InstanceBuffer.get(), static_cast<std::uint32_t>(i) * 16u * sizeof(float));
                m_CommandBuffer->DrawIndexedInstanced(1, mesh.IndexCount);
                ++m_Stats.DrawCalls;
            }
        }

        m_CommandBuffer->EndRenderPass();
        m_CommandBuffer->End();

        // ---- 7. 色调映射到最终目标 ----
        if (hdrReady)
        {
            RenderTonemapPass();
        }

        m_Stats.SubmitTimeMs = NowMs() - submitStart;
    }
}
