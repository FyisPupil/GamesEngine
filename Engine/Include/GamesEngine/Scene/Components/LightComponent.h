#pragma once
// =============================================================================
// LightComponent：方向光 / 点光 / 聚光
// 光照方向由同实体的 TransformComponent 决定（-Z 为照射方向）。
// =============================================================================
#include <cstdint>

#include <glm/glm.hpp>

namespace ge
{
    enum class LightType : std::uint8_t
    {
        Directional = 0,
        Point = 1,
        Spot = 2
    };

    struct LightComponent
    {
        LightType Type = LightType::Directional;
        glm::vec3 Color{1.0f, 1.0f, 1.0f};
        float Intensity = 1.0f;

        float Range = 10.0f;              // 点光/聚光有效距离
        float InnerConeDegrees = 15.0f;   // 聚光内锥角
        float OuterConeDegrees = 30.0f;   // 聚光外锥角

        bool CastShadows = true;
    };
}
