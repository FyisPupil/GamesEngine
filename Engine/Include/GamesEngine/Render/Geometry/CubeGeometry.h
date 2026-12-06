#pragma once
// =============================================================================
// 基础几何体生成（阶段 06 起供 Sandbox / Renderer 共用）
//
// 约定：
//   - 右手坐标系，三角形绕序为 CCW（从外侧看逆时针），配合默认的
//     GL_CCW + CullBack 才能正确剔除背面；
//   - 每个面 4 个独立顶点（位置/法线/UV 各不相同），共 24 个顶点；
//   - UV 原点在左下，与 OpenGL 纹理坐标一致。
// =============================================================================
#include <array>
#include <cstdint>

#include <glm/glm.hpp>

namespace ge::geometry
{
    struct MeshVertex
    {
        glm::vec3 Position;
        glm::vec3 Normal;
        glm::vec2 Uv;
    };

    inline constexpr std::uint32_t kCubeVertexCount = 24;
    inline constexpr std::uint32_t kCubeIndexCount = 36;

    // 生成以原点为中心、边长 2*halfExtent 的立方体
    std::array<MeshVertex, kCubeVertexCount> MakeCubeVertices(float halfExtent = 0.5f);
    std::array<std::uint32_t, kCubeIndexCount> MakeCubeIndices();
}
