#include "GamesEngine/Renderer/RenderQueue.h"

#include <algorithm>

namespace ge
{
    void RenderQueue::SortOpaqueFrontToBack()
    {
        std::sort(m_Items.begin(), m_Items.end(), [](const RenderItem& lhs, const RenderItem& rhs) {
            if (lhs.DistanceToCamera != rhs.DistanceToCamera)
            {
                return lhs.DistanceToCamera < rhs.DistanceToCamera;
            }
            // 距离相同的时候按网格句柄排序，保证结果稳定、便于对比帧间差异
            return lhs.Mesh < rhs.Mesh;
        });
    }
}
