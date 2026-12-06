#pragma once
// =============================================================================
// TransformSystem：把 TRS + 父子关系算成局部/世界矩阵
//
// 顺序很重要：本系统必须在 CameraSystem / 渲染之前执行。
// 父子关系用 TransformComponent::Parent 表示，形成森林；带环检测（深度上限）。
// =============================================================================
#include "GamesEngine/ECS/System.h"

namespace ge
{
    class TransformSystem final : public System
    {
    public:
        const char* GetName() const override { return "TransformSystem"; }
        void OnUpdate(Registry& registry, float deltaTime) override;
    };
}
