#pragma once
// =============================================================================
// RigidbodyComponent / ColliderComponent：物理占位（阶段 09 接入 Jolt Physics）
// 现在只是纯数据，不参与任何模拟；提前定好字段是为了让序列化格式稳定。
// =============================================================================
#include <cstdint>

#include <glm/glm.hpp>

namespace ge
{
    enum class MotionType : std::uint8_t
    {
        Static = 0,
        Kinematic = 1,
        Dynamic = 2
    };

    enum class ColliderShape : std::uint8_t
    {
        Box = 0,
        Sphere = 1,
        Capsule = 2,
        Mesh = 3
    };

    struct RigidbodyComponent
    {
        MotionType Motion = MotionType::Dynamic;
        float Mass = 1.0f;
        float Friction = 0.5f;
        float Restitution = 0.0f;
        float LinearDamping = 0.05f;
        float AngularDamping = 0.05f;
        bool UseGravity = true;
    };

    struct ColliderComponent
    {
        ColliderShape Shape = ColliderShape::Box;
        glm::vec3 HalfExtents{0.5f, 0.5f, 0.5f};
        float Radius = 0.5f;
        float Height = 1.0f;
        bool IsTrigger = false;
    };
}
