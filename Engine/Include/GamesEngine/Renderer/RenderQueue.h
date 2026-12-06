#pragma once
// =============================================================================
// RenderQueue：一帧内待绘制对象的收集与排序
//
// 阶段 07 第 1 步只做「不透明物体按距离由近到远」排序（利于 early-z）；
// 透明物体、材质分批、实例化都在后续步骤里加。
// =============================================================================
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

namespace ge
{
    struct MaterialComponent;

    struct RenderItem
    {
        std::uint64_t Mesh = 0;                  // Renderer 内部的网格句柄
        std::uint64_t MaterialKey = 0;           // 材质参数哈希，用于分桶
        const MaterialComponent* Material = nullptr; // 允许为空，表示用默认材质
        glm::mat4 Model{1.0f};                   // 已含父子层级的最终模型矩阵
        float DistanceToCamera = 0.0f;           // 用于排序
        bool CastShadow = true;
    };

    class RenderQueue
    {
    public:
        void Clear() { m_Items.clear(); }

        void Submit(const RenderItem& item) { m_Items.push_back(item); }

        // 分桶排序：材质键 → 网格 → 距离（同材质同网格的实体相邻，
        // 既减少状态切换，也是以后实例化合批的前提）
        void SortOpaqueByMaterial();

        const std::vector<RenderItem>& GetItems() const { return m_Items; }
        std::size_t GetCount() const { return m_Items.size(); }
        bool IsEmpty() const { return m_Items.empty(); }

    private:
        std::vector<RenderItem> m_Items;
    };
}
