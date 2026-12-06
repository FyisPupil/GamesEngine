#include "GamesEngine/Render/Geometry/CubeGeometry.h"

namespace ge::geometry
{
    namespace
    {
        // 每个面：法线 n，切向 u、v 满足 u × v = n，从而保证从外侧看是 CCW。
        // 顶点顺序：(-u-v), (+u-v), (+u+v), (-u+v)，UV 分别为 (0,0)/(1,0)/(1,1)/(0,1)。
        struct FaceTemplate
        {
            glm::vec3 Normal;
            glm::vec3 U;
            glm::vec3 V;
        };

        const FaceTemplate kFaces[6] = {
            // +X
            {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}},
            // -X
            {{-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}},
            // +Y
            {{0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}},
            // -Y
            {{0.0f, -1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},
            // +Z
            {{0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}},
            // -Z
            {{0.0f, 0.0f, -1.0f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}},
        };

        const glm::vec2 kFaceUvs[4] = {
            {0.0f, 0.0f},
            {1.0f, 0.0f},
            {1.0f, 1.0f},
            {0.0f, 1.0f},
        };
    }

    std::array<MeshVertex, kCubeVertexCount> MakeCubeVertices(float halfExtent)
    {
        std::array<MeshVertex, kCubeVertexCount> vertices{};

        for (std::uint32_t face = 0; face < 6u; ++face)
        {
            const FaceTemplate& faceTemplate = kFaces[face];
            const glm::vec3 center = faceTemplate.Normal * halfExtent;

            for (std::uint32_t corner = 0; corner < 4u; ++corner)
            {
                // (-u-v), (+u-v), (+u+v), (-u+v)
                const float uSign = (corner == 0u || corner == 3u) ? -1.0f : 1.0f;
                const float vSign = (corner < 2u) ? -1.0f : 1.0f;

                MeshVertex& vertex = vertices[face * 4u + corner];
                vertex.Position = center + (uSign * faceTemplate.U + vSign * faceTemplate.V) * halfExtent;
                vertex.Normal = faceTemplate.Normal;
                vertex.Uv = kFaceUvs[corner];
            }
        }

        return vertices;
    }

    std::array<std::uint32_t, kCubeIndexCount> MakeCubeIndices()
    {
        std::array<std::uint32_t, kCubeIndexCount> indices{};

        for (std::uint32_t face = 0; face < 6u; ++face)
        {
            const std::uint32_t base = face * 4u;
            const std::uint32_t offset = face * 6u;

            indices[offset + 0] = base + 0;
            indices[offset + 1] = base + 1;
            indices[offset + 2] = base + 2;

            indices[offset + 3] = base + 0;
            indices[offset + 4] = base + 2;
            indices[offset + 5] = base + 3;
        }

        return indices;
    }
}
