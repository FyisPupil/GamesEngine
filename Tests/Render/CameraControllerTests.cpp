#include <gtest/gtest.h>

#include <cmath>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "GamesEngine/Render/Camera/CameraController.h"

// -----------------------------------------------------------------------------
// 鼠标位移 → 视角
// -----------------------------------------------------------------------------
TEST(CameraControllerTests, MouseDeltaChangesYawAndPitch)
{
    ge::CameraController controller;
    controller.SetYawPitch(-90.0f, 0.0f);

    // 默认灵敏度 0.12 度/像素
    controller.AddMouseDelta(100.0f, 0.0f);
    EXPECT_NEAR(controller.GetYaw(), -78.0f, 1.0e-4f);
    EXPECT_NEAR(controller.GetPitch(), 0.0f, 1.0e-4f);

    // 屏幕 y 轴向下：鼠标上移（deltaY < 0）应当抬高视线
    controller.AddMouseDelta(0.0f, -50.0f);
    EXPECT_NEAR(controller.GetPitch(), 6.0f, 1.0e-4f);

    // 反向移动回到原点
    controller.AddMouseDelta(-100.0f, 50.0f);
    EXPECT_NEAR(controller.GetYaw(), -90.0f, 1.0e-4f);
    EXPECT_NEAR(controller.GetPitch(), 0.0f, 1.0e-4f);
}

TEST(CameraControllerTests, PitchIsClampedToAvoidGimbalLock)
{
    ge::CameraController controller;

    controller.AddMouseDelta(0.0f, -10000.0f);
    EXPECT_NEAR(controller.GetPitch(), 89.0f, 1.0e-4f);

    controller.AddMouseDelta(0.0f, 20000.0f);
    EXPECT_NEAR(controller.GetPitch(), -89.0f, 1.0e-4f);
}

TEST(CameraControllerTests, SensitivityScalesMouseDelta)
{
    ge::CameraController controller;
    controller.SetYawPitch(0.0f, 0.0f);
    controller.SetMouseSensitivity(0.5f);

    controller.AddMouseDelta(10.0f, 0.0f);
    EXPECT_NEAR(controller.GetYaw(), 5.0f, 1.0e-4f);
}

// -----------------------------------------------------------------------------
// 关键回归：控制器算出的朝向必须和写进 Transform 的欧拉角一致
// 否则画面会「转了但转错方向」——这类 bug 肉眼看得出、逻辑上难定位。
// -----------------------------------------------------------------------------
TEST(CameraControllerTests, ForwardMatchesEulerRotations)
{
    const float yawValues[] = {-180.0f, -135.0f, -90.0f, -45.0f, 0.0f, 45.0f, 90.0f, 135.0f, 179.0f};
    const float pitchValues[] = {-80.0f, -45.0f, -10.0f, 0.0f, 10.0f, 45.0f, 80.0f};

    for (const float yaw : yawValues)
    {
        for (const float pitch : pitchValues)
        {
            ge::CameraController controller;
            controller.SetYawPitch(yaw, pitch);

            // 用与 TransformComponent 相同的方式（Y → X → Z）组装旋转矩阵
            const glm::vec3 euler = controller.GetEulerRotations();
            glm::mat4 rotation(1.0f);
            rotation = glm::rotate(rotation, glm::radians(euler.y), glm::vec3(0.0f, 1.0f, 0.0f));
            rotation = glm::rotate(rotation, glm::radians(euler.x), glm::vec3(1.0f, 0.0f, 0.0f));
            rotation = glm::rotate(rotation, glm::radians(euler.z), glm::vec3(0.0f, 0.0f, 1.0f));

            const glm::vec3 fromEuler = glm::normalize(glm::vec3(rotation * glm::vec4(0.0f, 0.0f, -1.0f, 0.0f)));
            const glm::vec3 forward = controller.GetForward();

            EXPECT_NEAR(glm::length(fromEuler - forward), 0.0f, 1.0e-4f)
                << "yaw=" << yaw << " pitch=" << pitch;
        }
    }
}

TEST(CameraControllerTests, SyncFromForwardRoundTrips)
{
    ge::CameraController source;
    source.SetYawPitch(-37.0f, 22.0f);
    const glm::vec3 forward = source.GetForward();

    ge::CameraController restored;
    restored.SyncFromForward(forward);

    EXPECT_NEAR(glm::length(restored.GetForward() - forward), 0.0f, 1.0e-4f);
    EXPECT_NEAR(restored.GetPitch(), source.GetPitch(), 1.0e-4f);
}
