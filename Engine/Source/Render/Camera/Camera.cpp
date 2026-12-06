#include "GamesEngine/Render/Camera/Camera.h"

#include <algorithm>

#include <glm/gtc/matrix_transform.hpp>

namespace ge
{
    namespace
    {
        constexpr float kMinFov = 1.0f;
        constexpr float kMaxFov = 179.0f;
        constexpr float kMinAspect = 1.0e-4f;
    }

    PerspectiveCamera::PerspectiveCamera(float fovDegrees, float aspectRatio, float nearClip, float farClip)
        : m_FovDegrees(std::clamp(fovDegrees, kMinFov, kMaxFov)),
          m_AspectRatio(std::max(aspectRatio, kMinAspect)),
          m_NearClip(nearClip),
          m_FarClip(farClip)
    {
        if (m_FarClip <= m_NearClip)
        {
            m_FarClip = m_NearClip + 1.0f;
        }
        Recalculate();
    }

    void PerspectiveCamera::SetViewportSize(std::uint32_t width, std::uint32_t height)
    {
        if (height == 0)
        {
            return;
        }
        SetAspectRatio(static_cast<float>(width) / static_cast<float>(height));
    }

    void PerspectiveCamera::SetAspectRatio(float aspectRatio)
    {
        m_AspectRatio = std::max(aspectRatio, kMinAspect);
        UpdateProjection();
        Recalculate();
    }

    void PerspectiveCamera::SetFovDegrees(float fovDegrees)
    {
        m_FovDegrees = std::clamp(fovDegrees, kMinFov, kMaxFov);
        UpdateProjection();
        Recalculate();
    }

    void PerspectiveCamera::SetClipPlanes(float nearClip, float farClip)
    {
        m_NearClip = std::max(nearClip, 1.0e-4f);
        m_FarClip = std::max(farClip, m_NearClip + 1.0e-4f);
        UpdateProjection();
        Recalculate();
    }

    void PerspectiveCamera::LookAt(const glm::vec3& position, const glm::vec3& target, const glm::vec3& up)
    {
        m_Position = position;
        m_Up = up;

        const glm::vec3 direction = target - position;
        if (glm::length(direction) > 1.0e-6f)
        {
            m_Forward = glm::normalize(direction);
        }

        Recalculate();
    }

    void PerspectiveCamera::SetPosition(const glm::vec3& position)
    {
        m_Position = position;
        Recalculate();
    }

    void PerspectiveCamera::SetForward(const glm::vec3& direction)
    {
        if (glm::length(direction) > 1.0e-6f)
        {
            m_Forward = glm::normalize(direction);
            Recalculate();
        }
    }

    void PerspectiveCamera::SetView(const glm::vec3& position, const glm::vec3& forward, const glm::vec3& up)
    {
        m_Position = position;
        if (glm::length(forward) > 1.0e-6f)
        {
            m_Forward = glm::normalize(forward);
        }
        if (glm::length(up) > 1.0e-6f)
        {
            m_Up = glm::normalize(up);
        }
        Recalculate();
    }

    void PerspectiveCamera::UpdateProjection()
    {
        m_ProjectionMatrix = glm::perspective(glm::radians(m_FovDegrees), m_AspectRatio, m_NearClip, m_FarClip);
    }

    void PerspectiveCamera::Recalculate()
    {
        UpdateProjection();

        m_ViewMatrix = glm::lookAt(m_Position, m_Position + m_Forward, m_Up);
        m_ViewProjectionMatrix = m_ProjectionMatrix * m_ViewMatrix;
    }
}
