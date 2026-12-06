#include "GamesEngine/Render/Camera/CameraController.h"

#include <algorithm>
#include <cmath>

#include <glm/glm.hpp>

#include "GamesEngine/Core/KeyCodes.h"
#include "GamesEngine/Platform/Input.h"

namespace ge
{
    namespace
    {
        constexpr float kMaxPitch = 89.0f; // 防止万向锁
    }

    CameraController::CameraController(const glm::vec3& position) : m_Position(position) {}

    glm::vec3 CameraController::GetForward() const
    {
        const float yawRadians = glm::radians(m_Yaw);
        const float pitchRadians = glm::radians(m_Pitch);
        const float cosPitch = std::cos(pitchRadians);

        return glm::vec3(std::cos(yawRadians) * cosPitch,
                         std::sin(pitchRadians),
                         std::sin(yawRadians) * cosPitch);
    }

    glm::vec3 CameraController::GetEulerRotations() const
    {
        // TransformComponent 的欧拉顺序是 YXZ：先绕 Y 再绕 X。
        // 由 forward 反解：x = pitch，y = -yaw - 90 度。
        return glm::vec3(m_Pitch, -m_Yaw - 90.0f, 0.0f);
    }

    void CameraController::SetYawPitch(float yawDegrees, float pitchDegrees)
    {
        m_Yaw = yawDegrees;
        m_Pitch = std::clamp(pitchDegrees, -kMaxPitch, kMaxPitch);
    }

    void CameraController::SyncFromForward(const glm::vec3& forward)
    {
        const glm::vec3 direction = glm::length(forward) > 1.0e-6f ? glm::normalize(forward) : glm::vec3(0.0f, 0.0f, -1.0f);
        m_Pitch = glm::degrees(std::asin(std::clamp(direction.y, -1.0f, 1.0f)));
        m_Yaw = glm::degrees(std::atan2(direction.z, direction.x));
    }

    void CameraController::AddMouseDelta(float deltaX, float deltaY)
    {
        // 像素位移 → 角度；yaw 向右为正，pitch 向上为正（屏幕 y 轴向下，所以取负）
        m_Yaw += deltaX * m_MouseSensitivity;
        m_Pitch = std::clamp(m_Pitch - deltaY * m_MouseSensitivity, -kMaxPitch, kMaxPitch);
    }

    void CameraController::OnUpdate(float deltaTime)
    {
        if (deltaTime <= 0.0f)
        {
            return;
        }

        // ---- 鼠标视角：光标锁定（FPS 式）或按住鼠标右键拖动（编辑器式）都生效 ----
        const bool lookActive = Input::IsCursorLocked() || Input::IsMouseButtonPressed(Mouse::ButtonRight);
        if (lookActive)
        {
            const auto [mouseX, mouseY] = Input::GetMousePosition();
            if (m_FirstMouseSample)
            {
                // 刚开始看的时候只记录起点，避免第一帧跳变
                m_LastMouseX = mouseX;
                m_LastMouseY = mouseY;
                m_FirstMouseSample = false;
            }
            else
            {
                AddMouseDelta(mouseX - m_LastMouseX, mouseY - m_LastMouseY);
                m_LastMouseX = mouseX;
                m_LastMouseY = mouseY;
            }
        }
        else
        {
            m_FirstMouseSample = true;
        }

        // ---- 移动基向量 ----
        const glm::vec3 forward = GetForward();
        const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
        const glm::vec3 right = glm::normalize(glm::cross(forward, worldUp));
        const glm::vec3 up = glm::normalize(glm::cross(right, forward));

        float speed = m_MoveSpeed;
        if (Input::IsKeyPressed(Key::LeftShift))
        {
            speed *= 4.0f;
        }
        else if (Input::IsKeyPressed(Key::LeftControl))
        {
            speed *= 0.25f;
        }

        const float step = speed * deltaTime;
        if (Input::IsKeyPressed(Key::W)) m_Position += forward * step;
        if (Input::IsKeyPressed(Key::S)) m_Position -= forward * step;
        if (Input::IsKeyPressed(Key::D)) m_Position += right * step;
        if (Input::IsKeyPressed(Key::A)) m_Position -= right * step;
        if (Input::IsKeyPressed(Key::E)) m_Position += up * step;
        if (Input::IsKeyPressed(Key::Q)) m_Position -= up * step;
    }
}
