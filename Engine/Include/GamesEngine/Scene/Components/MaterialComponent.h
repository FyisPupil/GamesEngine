#pragma once
// =============================================================================
// MaterialComponent：材质参数（PBR 简化模型）
// 阶段 07 Renderer 会把这里的数据打包成 uniform block / 描述符。
// =============================================================================
#include <cstdint>
#include <string>

#include <glm/glm.hpp>

namespace ge
{
    struct MaterialComponent
    {
        glm::vec4 Albedo{1.0f, 1.0f, 1.0f, 1.0f};
        float Metallic = 0.0f;
        float Roughness = 0.5f;
        float AmbientOcclusion = 1.0f;

        glm::vec3 Emissive{0.0f};
        float EmissiveStrength = 0.0f;

        glm::vec2 UvScale{1.0f, 1.0f};
        glm::vec2 UvOffset{0.0f, 0.0f};

        std::string ShaderPath;      // 空表示使用默认 PBR 着色器
        std::uint64_t AlbedoTexture = 0; // 后端无关的纹理句柄（阶段 08 换成 AssetHandle）
    };
}
