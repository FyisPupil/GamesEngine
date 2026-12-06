#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <set>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "GamesEngine/Render/Geometry/CubeGeometry.h"

namespace
{
    constexpr float kHalfExtent = 0.75f;
}

TEST(CubeGeometryTests, HasExpectedCounts)
{
    const auto vertices = ge::geometry::MakeCubeVertices(kHalfExtent);
    const auto indices = ge::geometry::MakeCubeIndices();

    EXPECT_EQ(vertices.size(), ge::geometry::kCubeVertexCount);
    EXPECT_EQ(indices.size(), ge::geometry::kCubeIndexCount);
    EXPECT_EQ(ge::geometry::kCubeVertexCount, 24u);
    EXPECT_EQ(ge::geometry::kCubeIndexCount, 36u);

    for (std::uint32_t index : indices)
    {
        EXPECT_LT(index, vertices.size());
    }
}

TEST(CubeGeometryTests, AllPositionsLieOnCubeSurface)
{
    const auto vertices = ge::geometry::MakeCubeVertices(kHalfExtent);

    for (const auto& vertex : vertices)
    {
        EXPECT_NEAR(std::abs(vertex.Position.x), kHalfExtent, 1.0e-5f);
        EXPECT_NEAR(std::abs(vertex.Position.y), kHalfExtent, 1.0e-5f);
        EXPECT_NEAR(std::abs(vertex.Position.z), kHalfExtent, 1.0e-5f);
    }
}

TEST(CubeGeometryTests, NormalsAreUnitAndAxisAligned)
{
    const auto vertices = ge::geometry::MakeCubeVertices(kHalfExtent);

    for (const auto& vertex : vertices)
    {
        EXPECT_NEAR(glm::length(vertex.Normal), 1.0f, 1.0e-6f);

        const float sum = std::abs(vertex.Normal.x) + std::abs(vertex.Normal.y) + std::abs(vertex.Normal.z);
        EXPECT_NEAR(sum, 1.0f, 1.0e-6f) << "法线必须是轴向单位向量";
    }
}

TEST(CubeGeometryTests, UvsStayInUnitSquare)
{
    const auto vertices = ge::geometry::MakeCubeVertices(kHalfExtent);

    for (const auto& vertex : vertices)
    {
        EXPECT_GE(vertex.Uv.x, 0.0f);
        EXPECT_LE(vertex.Uv.x, 1.0f);
        EXPECT_GE(vertex.Uv.y, 0.0f);
        EXPECT_LE(vertex.Uv.y, 1.0f);
    }
}

// 关键回归：曾经因为每个面的绕序不一致，开启背面剔除后正面被剔掉，
// 渲染结果是「薄片 + 畸形四边形」。这里把绕序钉死在测试里。
TEST(CubeGeometryTests, TrianglesAreCounterClockwiseWhenSeenFromOutside)
{
    const auto vertices = ge::geometry::MakeCubeVertices(kHalfExtent);
    const auto indices = ge::geometry::MakeCubeIndices();

    for (std::size_t triangle = 0; triangle < indices.size() / 3u; ++triangle)
    {
        const auto& v0 = vertices[indices[triangle * 3u + 0]];
        const auto& v1 = vertices[indices[triangle * 3u + 1]];
        const auto& v2 = vertices[indices[triangle * 3u + 2]];

        const glm::vec3 geometricNormal = glm::cross(v1.Position - v0.Position, v2.Position - v0.Position);

        ASSERT_GT(glm::length(geometricNormal), 1.0e-6f) << "三角形 " << triangle << " 退化";

        // 三个顶点的法线应一致，且与几何法线同向（点积 > 0 表示 CCW 朝外）
        EXPECT_NEAR(glm::length(v0.Normal - v1.Normal), 0.0f, 1.0e-6f);
        EXPECT_NEAR(glm::length(v1.Normal - v2.Normal), 0.0f, 1.0e-6f);

        const float dot = glm::dot(glm::normalize(geometricNormal), v0.Normal);
        EXPECT_GT(dot, 0.999f) << "三角形 " << triangle << " 绕序反了（会导致被背面剔除）";
    }
}

TEST(CubeGeometryTests, FacesCoverAllSixDirections)
{
    const auto vertices = ge::geometry::MakeCubeVertices(kHalfExtent);

    std::set<std::tuple<int, int, int>> normals;
    for (std::size_t face = 0; face < 6u; ++face)
    {
        const glm::vec3& normal = vertices[face * 4u].Normal;
        normals.emplace(static_cast<int>(normal.x), static_cast<int>(normal.y), static_cast<int>(normal.z));
    }

    EXPECT_EQ(normals.size(), 6u) << "六个面必须有六个不同朝向";
    EXPECT_EQ(normals.count({1, 0, 0}), 1u);
    EXPECT_EQ(normals.count({-1, 0, 0}), 1u);
    EXPECT_EQ(normals.count({0, 1, 0}), 1u);
    EXPECT_EQ(normals.count({0, -1, 0}), 1u);
    EXPECT_EQ(normals.count({0, 0, 1}), 1u);
    EXPECT_EQ(normals.count({0, 0, -1}), 1u);
}
