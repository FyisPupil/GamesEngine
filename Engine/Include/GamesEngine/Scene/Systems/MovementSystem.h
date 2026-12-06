#pragma once
// =============================================================================
// MovementSystem：把 VelocityComponent 积分到 TransformComponent
// 纯运动学，不涉及物理求解（阶段 09 由 Jolt 接管动力学刚体）。
// =============================================================================
#include "GamesEngine/ECS/System.h"

namespace ge
{
    class MovementSystem final : public System
    {
    public:
        const char* GetName() const override { return "MovementSystem"; }
        void OnUpdate(Registry& registry, float deltaTime) override;
    };
}
