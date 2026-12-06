#pragma once
// =============================================================================
// 材质哈希：把 MaterialComponent 的参数压成 64 位键
//
// 用途：渲染队列按材质键排序，让相同材质的实体连续提交，
// 减少 uniform 上传（也是以后做实例化的前提：同材质+同网格可以合批）。
// 注意：这是「值相等」的哈希，不保证跨进程稳定（Float 的 NaN/-0 不参与比较）。
// =============================================================================
#include <cstdint>

namespace ge
{
    struct MaterialComponent;

    std::uint64_t ComputeMaterialKey(const MaterialComponent& material);
}
