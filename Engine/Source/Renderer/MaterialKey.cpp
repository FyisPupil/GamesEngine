#include "GamesEngine/Renderer/MaterialKey.h"

#include <cstddef>
#include <functional>

#include <glm/glm.hpp>

#include "GamesEngine/Scene/Components/MaterialComponent.h"

namespace ge
{
    namespace
    {
        constexpr std::uint64_t kFnvOffsetBasis = 1469598103934665603ull;
        constexpr std::uint64_t kFnvPrime = 1099511628211ull;

        void HashBytes(std::uint64_t& hash, const void* data, std::size_t size)
        {
            const auto* bytes = static_cast<const std::uint8_t*>(data);
            for (std::size_t i = 0; i < size; ++i)
            {
                hash ^= bytes[i];
                hash *= kFnvPrime;
            }
        }

        void HashFloat(std::uint64_t& hash, float value)
        {
            HashBytes(hash, &value, sizeof(value));
        }

        void HashVec2(std::uint64_t& hash, const glm::vec2& value)
        {
            HashFloat(hash, value.x);
            HashFloat(hash, value.y);
        }

        void HashVec3(std::uint64_t& hash, const glm::vec3& value)
        {
            HashFloat(hash, value.x);
            HashFloat(hash, value.y);
            HashFloat(hash, value.z);
        }
    }

    std::uint64_t ComputeMaterialKey(const MaterialComponent& material)
    {
        std::uint64_t hash = kFnvOffsetBasis;

        HashFloat(hash, material.Albedo.x);
        HashFloat(hash, material.Albedo.y);
        HashFloat(hash, material.Albedo.z);
        HashFloat(hash, material.Albedo.w);

        HashFloat(hash, material.Metallic);
        HashFloat(hash, material.Roughness);
        HashFloat(hash, material.AmbientOcclusion);

        HashVec3(hash, material.Emissive);
        HashFloat(hash, material.EmissiveStrength);

        HashVec2(hash, material.UvScale);
        HashVec2(hash, material.UvOffset);

        // 不同着色器意味着不同管线，必须分桶
        HashBytes(hash, material.ShaderPath.data(), material.ShaderPath.size());

        return hash;
    }
}
