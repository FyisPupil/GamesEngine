#include "GamesEngine/Renderer/LightData.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "GamesEngine/ECS/Registry.h"
#include "GamesEngine/Scene/Components/LightComponent.h"
#include "GamesEngine/Scene/Components/TransformComponent.h"

namespace ge
{
    namespace
    {
        float ConeCosine(float degrees)
        {
            return std::cos(glm::radians(std::clamp(degrees, 0.0f, 180.0f)));
        }
    }

    LightPackingResult CollectLights(Registry& registry, GpuLight* outLights, std::uint32_t capacity)
    {
        LightPackingResult result;

        if (outLights == nullptr || capacity == 0)
        {
            return result;
        }

        // 先收集到临时数组再排序，避免一边遍历一边排序
        std::vector<GpuLight> collected;
        collected.reserve(kMaxRendererLights * 2);

        auto view = registry.View<LightComponent, TransformComponent>();
        view.each([&collected](Entity, LightComponent& light, TransformComponent& transform) {
            const glm::mat4& world = transform.WorldMatrix;

            GpuLight gpuLight;
            gpuLight.Position = glm::vec3(world[3]);

            // 光照沿实体本地 -Z 传播（与摄像机的前向约定一致）
            const glm::vec3 forward = glm::vec3(world[2]);
            gpuLight.Direction = glm::length(forward) > 1.0e-6f ? -glm::normalize(forward)
                                                               : glm::vec3(0.0f, -1.0f, 0.0f);
            gpuLight.Color = light.Color * std::max(light.Intensity, 0.0f);
            gpuLight.Range = std::max(light.Range, 0.01f);
            gpuLight.InnerCos = ConeCosine(light.InnerConeDegrees);
            gpuLight.OuterCos = ConeCosine(light.OuterConeDegrees);

            switch (light.Type)
            {
            case LightType::Point: gpuLight.Type = GpuLightType::Point; break;
            case LightType::Spot: gpuLight.Type = GpuLightType::Spot; break;
            case LightType::Directional:
            default: gpuLight.Type = GpuLightType::Directional; break;
            }

            collected.push_back(gpuLight);
        });

        // 方向光优先（几乎总是要参与全局照明），其余按强度（颜色亮度）降序
        std::stable_sort(collected.begin(), collected.end(), [](const GpuLight& lhs, const GpuLight& rhs) {
            const bool lhsDirectional = lhs.Type == GpuLightType::Directional;
            const bool rhsDirectional = rhs.Type == GpuLightType::Directional;
            if (lhsDirectional != rhsDirectional)
            {
                return lhsDirectional;
            }
            const float lhsLuma = lhs.Color.r * 0.2126f + lhs.Color.g * 0.7152f + lhs.Color.b * 0.0722f;
            const float rhsLuma = rhs.Color.r * 0.2126f + rhs.Color.g * 0.7152f + rhs.Color.b * 0.0722f;
            return lhsLuma > rhsLuma;
        });

        const std::uint32_t toCopy = std::min<std::uint32_t>(static_cast<std::uint32_t>(collected.size()), capacity);
        for (std::uint32_t i = 0; i < toCopy; ++i)
        {
            outLights[i] = collected[i];
        }

        result.Count = toCopy;
        result.Dropped = static_cast<std::uint32_t>(collected.size()) - toCopy;
        return result;
    }
}
