#include <gtest/gtest.h>

#include <cmath>

#include <glm/glm.hpp>

#include "GamesEngine/Render/Camera/Camera.h"

TEST(PerspectiveCameraTests, ProjectionHasExpectedDiagonal)
{
    constexpr float fov = 60.0f;
    constexpr float aspect = 16.0f / 9.0f;
    ge::PerspectiveCamera camera(fov, aspect, 0.1f, 1000.0f);

    const glm::mat4& projection = camera.GetProjectionMatrix();
    const float tanHalfFov = std::tan(glm::radians(fov) * 0.5f);

    EXPECT_NEAR(projection[0][0], 1.0f / (aspect * tanHalfFov), 1.0e-5f);
    EXPECT_NEAR(projection[1][1], 1.0f / tanHalfFov, 1.0e-5f);
    // 右手系、深度 -1..1：m[2][3] == -1
    EXPECT_NEAR(projection[2][3], -1.0f, 1.0e-6f);
    EXPECT_NEAR(projection[2][2], (1000.0f + 0.1f) / (0.1f - 1000.0f), 1.0e-3f);
}

TEST(PerspectiveCameraTests, ViewportSizeUpdatesAspectRatio)
{
    ge::PerspectiveCamera camera(60.0f, 1.0f, 0.1f, 100.0f);

    camera.SetViewportSize(1280, 720);
    EXPECT_NEAR(camera.GetAspectRatio(), 1280.0f / 720.0f, 1.0e-6f);
    EXPECT_NEAR(camera.GetProjectionMatrix()[0][0], 1.0f / ((1280.0f / 720.0f) * std::tan(glm::radians(30.0f))),
                1.0e-5f);

    camera.SetViewportSize(800, 600);
    EXPECT_NEAR(camera.GetAspectRatio(), 4.0f / 3.0f, 1.0e-6f);

    // 高度为 0 时不应破坏已有 aspect
    camera.SetViewportSize(0, 0);
    EXPECT_NEAR(camera.GetAspectRatio(), 4.0f / 3.0f, 1.0e-6f);
}

TEST(PerspectiveCameraTests, LookAtPlacesEyeAtOriginInViewSpace)
{
    ge::PerspectiveCamera camera;
    camera.LookAt(glm::vec3(0.0f, 0.0f, 3.0f), glm::vec3(0.0f));
    camera.SetAspectRatio(1.0f);

    const glm::mat4& view = camera.GetViewMatrix();

    const glm::vec4 eye = view * glm::vec4(0.0f, 0.0f, 3.0f, 1.0f);
    EXPECT_NEAR(eye.x, 0.0f, 1.0e-5f);
    EXPECT_NEAR(eye.y, 0.0f, 1.0e-5f);
    EXPECT_NEAR(eye.z, 0.0f, 1.0e-5f);

    // 目标点在相机前方 3 个单位（视图空间 -Z）
    const glm::vec4 target = view * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    EXPECT_NEAR(target.z, -3.0f, 1.0e-5f);
}

TEST(PerspectiveCameraTests, ForwardIsNormalizedAndMatchesLookDirection)
{
    ge::PerspectiveCamera camera;
    camera.LookAt(glm::vec3(1.0f, 2.0f, 3.0f), glm::vec3(1.0f, 2.0f, 4.0f));

    const glm::vec3& forward = camera.GetForward();
    EXPECT_NEAR(glm::length(forward), 1.0f, 1.0e-5f);
    EXPECT_NEAR(forward.x, 0.0f, 1.0e-5f);
    EXPECT_NEAR(forward.y, 0.0f, 1.0e-5f);
    EXPECT_NEAR(forward.z, 1.0f, 1.0e-5f);

    EXPECT_EQ(camera.GetPosition(), glm::vec3(1.0f, 2.0f, 3.0f));
}

TEST(PerspectiveCameraTests, ViewProjectionIsProjectionTimesView)
{
    ge::PerspectiveCamera camera(75.0f, 1.5f, 0.5f, 200.0f);
    camera.LookAt(glm::vec3(2.0f, 3.0f, 4.0f), glm::vec3(0.0f));

    const glm::mat4 expected = camera.GetProjectionMatrix() * camera.GetViewMatrix();
    const glm::mat4& actual = camera.GetViewProjectionMatrix();

    for (int column = 0; column < 4; ++column)
    {
        for (int row = 0; row < 4; ++row)
        {
            EXPECT_NEAR(actual[column][row], expected[column][row], 1.0e-6f);
        }
    }
}

TEST(PerspectiveCameraTests, SetPositionKeepsOrientation)
{
    ge::PerspectiveCamera camera;
    camera.LookAt(glm::vec3(0.0f, 0.0f, 5.0f), glm::vec3(0.0f));
    const glm::vec3 forward = camera.GetForward();

    camera.SetPosition(glm::vec3(4.0f, 0.0f, 5.0f));

    EXPECT_EQ(camera.GetPosition(), glm::vec3(4.0f, 0.0f, 5.0f));
    EXPECT_EQ(camera.GetForward(), forward);

    // 位置变了，视图矩阵也应当更新
    const glm::vec4 eye = camera.GetViewMatrix() * glm::vec4(4.0f, 0.0f, 5.0f, 1.0f);
    EXPECT_NEAR(eye.x, 0.0f, 1.0e-5f);
    EXPECT_NEAR(eye.z, 0.0f, 1.0e-5f);
}

TEST(PerspectiveCameraTests, ClipPlanesAreSanitized)
{
    ge::PerspectiveCamera camera(60.0f, 1.0f, 1.0f, 0.5f); // far < near，应被修正
    EXPECT_GT(camera.GetFarClip(), camera.GetNearClip());
}
