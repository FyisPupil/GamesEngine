#include "GamesEngine/Renderer/RenderQueue.h"

#include <algorithm>

namespace ge
{
    void RenderQueue::SortOpaqueByMaterial()
    {
        std::sort(m_Items.begin(), m_Items.end(), [](const RenderItem& lhs, const RenderItem& rhs) {
            if (lhs.MaterialKey != rhs.MaterialKey)
            {
                return lhs.MaterialKey < rhs.MaterialKey; // 同材质的实体聚在一起
            }
            if (lhs.Mesh != rhs.Mesh)
            {
                return lhs.Mesh < rhs.Mesh;               // 同网格聚在一起（实例化的前提）
            }
            return lhs.DistanceToCamera < rhs.DistanceToCamera; // 同材质同网格内由近到远
        });
    }
}
