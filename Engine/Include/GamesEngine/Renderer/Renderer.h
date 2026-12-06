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
        double CollectTimeMs = 0.0;
        double SortTimeMs = 0.0;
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
        void SetDirectionalLight(const glm::vec3& directionToLight, const glm::vec3& color, float ambient);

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

        rhi::RHIDevice& m_Device;

        std::shared_ptr<rhi::RHIShader> m_Shader;
        std::unique_ptr<rhi::RHIPipeline> m_Pipeline;
        std::unique_ptr<rhi::RHITexture> m_DefaultTexture;
        std::unique_ptr<rhi::RHISampler> m_Sampler;
        std::unique_ptr<rhi::RHICommandBuffer> m_CommandBuffer;

        std::unordered_map<std::uint64_t, std::unique_ptr<GpuMesh>> m_Meshes;
        std::unordered_map<std::string, MeshHandle> m_MeshesByName;
        std::uint64_t m_NextMeshHandle = 1;

        RenderQueue m_Queue;
        RendererStats m_Stats;

        rhi::RHIFramebuffer* m_Target = nullptr;
        std::uint32_t m_ViewportWidth = 0;
        std::uint32_t m_ViewportHeight = 0;
        glm::vec4 m_ClearColor{0.07f, 0.08f, 0.10f, 1.0f};

        glm::vec3 m_LightDirection{0.45f, 0.8f, 0.55f};
        glm::vec3 m_LightColor{1.0f, 0.97f, 0.92f};
        float m_Ambient = 0.18f;

        bool m_Valid = false;
        bool m_WarnedNoCamera = false;
    };
}
