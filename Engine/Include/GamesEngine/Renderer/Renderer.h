#pragma once
// =============================================================================
// Renderer：把 ECS 场景渲染出来
//
// 职责边界：
//   - 只通过 RHI 接口提交绘制，不出现任何 gl* 调用；
//   - 只读 Scene 的组件（Transform / Mesh / Material / Camera），不修改它们；
//   - 网格、着色器、管线、默认纹理都在内部管理，阶段 08 换成资产系统后
//     只需要替换「网格从哪来」，RenderQueue 与绘制流程不变。
// =============================================================================
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

#include <glm/glm.hpp>

#include "GamesEngine/RHI/RHIDevice.h"
#include "GamesEngine/Render/Geometry/CubeGeometry.h"
#include "GamesEngine/Renderer/RenderQueue.h"
#include "GamesEngine/Scene/Components/MaterialComponent.h"

namespace ge
{
    class Scene;
    struct MaterialComponent;

    using MeshHandle = std::uint64_t;
    inline constexpr MeshHandle kInvalidMeshHandle = 0;

    struct RendererStats
    {
        std::uint32_t TotalEntities = 0;   // 带 Transform+Mesh 的实体数
        std::uint32_t VisibleMeshes = 0;   // 进入渲染队列的数量
        std::uint32_t DrawCalls = 0;
        std::uint32_t Skipped = 0;         // 不可见 / 网格缺失
        std::uint32_t LightsUsed = 0;
        std::uint32_t LightsDropped = 0;   // 超出容量被丢弃的光源
        std::uint32_t MaterialSwitches = 0; // 材质 uniform 重新上传次数
        std::uint32_t MeshSwitches = 0;     // 顶点/索引缓冲重新绑定次数
        std::uint32_t ShadowDrawCalls = 0;  // 阴影贴图 Pass 的绘制次数
        std::uint32_t Batches = 0;          // 批次数量（同网格 + 同材质为一组）
        std::uint32_t Instances = 0;        // 实例总数
        double CollectTimeMs = 0.0;
        double SortTimeMs = 0.0;
        double ShadowTimeMs = 0.0;
        double SubmitTimeMs = 0.0;         // RHI 命令提交（GL 下即绘制耗时）
    };

    class Renderer
    {
    public:
        explicit Renderer(rhi::RHIDevice& device);
        ~Renderer();

        Renderer(const Renderer&) = delete;
        Renderer& operator=(const Renderer&) = delete;

        // ---- 网格（阶段 08 之前由代码生成）----
        MeshHandle CreateMeshFromGeometry(std::string_view debugName,
                                          const geometry::MeshVertex* vertices,
                                          std::uint32_t vertexCount,
                                          const std::uint32_t* indices,
                                          std::uint32_t indexCount);
        MeshHandle FindMesh(std::string_view debugName) const;
        void DestroyMesh(MeshHandle handle);
        void ClearMeshes();

        // ---- 渲染目标与状态 ----
        void SetTarget(rhi::RHIFramebuffer* target) { m_Target = target; }
        void SetViewportSize(std::uint32_t width, std::uint32_t height);
        void SetClearColor(const glm::vec4& color) { m_ClearColor = color; }
        // 环境光强度（光源本身来自场景里的 LightComponent）
        void SetAmbient(float ambient) { m_Ambient = ambient; }
        float GetAmbient() const { return m_Ambient; }

        // 方向光阴影（2048x2048 深度贴图 + PCF）
        void SetShadowsEnabled(bool enabled) { m_ShadowsEnabled = enabled; }
        bool AreShadowsEnabled() const { return m_ShadowsEnabled; }
        void SetShadowMapSize(std::uint32_t size);

        // HDR → ACES 色调映射的曝光系数
        void SetExposure(float exposure) { m_Exposure = exposure; }
        float GetExposure() const { return m_Exposure; }

        // 实例化开关：关掉后回退到逐实体绘制（用于对比/排查 GPU 兼容问题）
        void SetInstancingEnabled(bool enabled) { m_InstancingEnabled = enabled; }
        bool IsInstancingEnabled() const { return m_InstancingEnabled; }

        // ---- 每帧 ----
        void Render(Scene& scene);

        const RendererStats& GetStats() const { return m_Stats; }
        const RenderQueue& GetRenderQueue() const { return m_Queue; }

        bool IsValid() const { return m_Valid; }

    private:
        struct GpuMesh
        {
            std::string Name;
            std::unique_ptr<rhi::RHIBuffer> VertexBuffer;
            std::unique_ptr<rhi::RHIBuffer> IndexBuffer;
            std::uint32_t IndexCount = 0;
            std::uint32_t VertexCount = 0;
        };

        bool InitializePipeline();
        bool CreateShadowResources(std::uint32_t size);
        bool CreateTonemapResources();
        bool EnsureHdrTarget(std::uint32_t width, std::uint32_t height);

        glm::mat4 ComputeLightSpaceMatrix(const std::vector<RenderItem>& items, const glm::vec3& lightDirection) const;
        void RenderShadowPass(const std::vector<RenderItem>& items);
        void RenderTonemapPass();

        // 把排序后的渲染项划分成「同网格 + 同材质」的批次，并准备实例矩阵数据
        void BuildBatches(const std::vector<RenderItem>& items);
        bool EnsureInstanceBuffer(std::uint32_t instanceCount);

        rhi::RHIDevice& m_Device;

        std::shared_ptr<rhi::RHIShader> m_Shader;
        std::unique_ptr<rhi::RHIPipeline> m_Pipeline;
        std::unique_ptr<rhi::RHITexture> m_DefaultTexture;
        std::unique_ptr<rhi::RHISampler> m_Sampler;
        std::unique_ptr<rhi::RHICommandBuffer> m_CommandBuffer;

        // ---- 阴影 ----
        std::shared_ptr<rhi::RHIShader> m_ShadowShader;
        std::unique_ptr<rhi::RHIPipeline> m_ShadowPipeline;
        std::unique_ptr<rhi::RHIFramebuffer> m_ShadowTarget;
        std::unique_ptr<rhi::RHISampler> m_ShadowSampler;
        std::uint32_t m_ShadowMapSize = 2048;
        glm::mat4 m_LightViewProjection{1.0f};
        bool m_ShadowsEnabled = true;
        bool m_WarnedNoDirectionalLight = false;

        // ---- HDR + 色调映射 ----
        std::unique_ptr<rhi::RHIFramebuffer> m_HdrTarget;
        std::uint32_t m_HdrWidth = 0;
        std::uint32_t m_HdrHeight = 0;
        std::shared_ptr<rhi::RHIShader> m_TonemapShader;
        std::unique_ptr<rhi::RHIPipeline> m_TonemapPipeline;
        std::unique_ptr<rhi::RHIBuffer> m_FullscreenTriangle;
        std::unique_ptr<rhi::RHISampler> m_LinearClampSampler;
        float m_Exposure = 1.0f;

        std::unordered_map<std::uint64_t, std::unique_ptr<GpuMesh>> m_Meshes;
        std::unordered_map<std::string, MeshHandle> m_MeshesByName;
        std::uint64_t m_NextMeshHandle = 1;

        RenderQueue m_Queue;
        RendererStats m_Stats;

        struct Batch
        {
            std::uint64_t MaterialKey = 0;
            MeshHandle Mesh = 0;
            std::uint32_t FirstInstance = 0;
            std::uint32_t InstanceCount = 0;
        };

        std::vector<Batch> m_Batches;
        std::vector<float> m_InstanceScratch; // 每实例 16 个 float
        std::unique_ptr<rhi::RHIBuffer> m_InstanceBuffer;
        std::uint32_t m_InstanceCapacity = 0;
        bool m_InstancingEnabled = true;

        MaterialComponent m_DefaultMaterial;
        std::uint64_t m_DefaultMaterialKey = 0;
        bool m_WarnedLightOverflow = false;

        rhi::RHIFramebuffer* m_Target = nullptr;
        std::uint32_t m_ViewportWidth = 0;
        std::uint32_t m_ViewportHeight = 0;
        glm::vec4 m_ClearColor{0.07f, 0.08f, 0.10f, 1.0f};

        float m_Ambient = 0.18f;

        bool m_Valid = false;
        bool m_WarnedNoCamera = false;
    };
}
