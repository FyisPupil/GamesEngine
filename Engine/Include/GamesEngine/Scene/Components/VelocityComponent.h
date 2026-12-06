#pragma once
// =============================================================================
// VelocityComponent：线速度 / 角速度（单位：米每秒、度每秒）
// MovementSystem 每帧把它积分到 TransformComponent 上。
// =============================================================================
#include <glm/glm.hpp>

namespace ge
{
    struct VelocityComponent
    {
        glm::vec3 Linear{0.0f};
        glm::vec3 AngularDegrees{0.0f};
    };
}
