#pragma once
// =============================================================================
// 光源打包（与具体图形 API 无关）
//
// 把 ECS 里的 LightComponent + TransformComponent 转成渲染器用的 SoA/AoS 数据。
// 抽成独立函数的原因：这一层是纯数据转换，可以完全脱离 GPU 单元测试。
// =============================================================================
#include <cstdint>

#include <glm/glm.hpp>

namespace ge
{
    class Registry;

    inline constexpr std::uint32_t kMaxRendererLights = 16;

    enum class GpuLightType : std::int32_t
    {
        Directional = 0,
        Point = 1,
        Spot = 2
    };

    struct GpuLight
    {
        glm::vec3 Position{0.0f};                // 点光/聚光的世界位置
        glm::vec3 Direction{0.0f, -1.0f, 0.0f};  // 光线传播方向（单位向量，方向光/聚光有效）
        glm::vec3 Color{1.0f};                   // 已乘强度
        float Range = 10.0f;
        float InnerCos = 0.9f;                   // 聚光内锥角的余弦
        float OuterCos = 0.8f;                   // 聚光外锥角的余弦
        GpuLightType Type = GpuLightType::Directional;
    };

    struct LightPackingResult
    {
        std::uint32_t Count = 0;   // 实际写入的数量
        std::uint32_t Dropped = 0; // 超出容量被丢弃的数量
    };

    // 把场景里的光源写进 outLights（最多 capacity 个）。方向光优先，其余按强度降序，
    // 这样容量不够时先丢掉最弱的灯。
    LightPackingResult CollectLights(Registry& registry, GpuLight* outLights, std::uint32_t capacity);
}
