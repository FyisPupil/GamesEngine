#pragma once
// =============================================================================
// Camera / PerspectiveCamera：视图与投影矩阵
//
// 分层说明：这里只有数学，不涉及任何图形 API，因此可以放在 Renderer 之外被
// Scene / Sandbox / 以后的 RHI 后端共同使用。
// =============================================================================
#include <cstdint>

#include <glm/glm.hpp>

namespace ge
{
    class Camera
    {
    public:
        virtual ~Camera() = default;

        virtual const glm::mat4& GetProjectionMatrix() const = 0;
        virtual void Recalculate() = 0;

        const glm::mat4& GetViewMatrix() const { return m_ViewMatrix; }
        const glm::mat4& GetViewProjectionMatrix() const { return m_ViewProjectionMatrix; }

        const glm::vec3& GetPosition() const { return m_Position; }
        const glm::vec3& GetForward() const { return m_Forward; }
        const glm::vec3& GetUp() const { return m_Up; }

    protected:
        glm::mat4 m_ViewMatrix{1.0f};
        glm::mat4 m_ViewProjectionMatrix{1.0f};
        glm::vec3 m_Position{0.0f, 0.0f, 3.0f};
        glm::vec3 m_Forward{0.0f, 0.0f, -1.0f};
        glm::vec3 m_Up{0.0f, 1.0f, 0.0f};
    };

    class PerspectiveCamera final : public Camera
    {
    public:
        explicit PerspectiveCamera(float fovDegrees = 60.0f,
                                   float aspectRatio = 16.0f / 9.0f,
                                   float nearClip = 0.1f,
                                   float farClip = 1000.0f);

        // ---- 投影 ----
        void SetViewportSize(std::uint32_t width, std::uint32_t height);
        void SetAspectRatio(float aspectRatio);
        void SetFovDegrees(float fovDegrees);
        void SetClipPlanes(float nearClip, float farClip);

        float GetFovDegrees() const { return m_FovDegrees; }
        float GetAspectRatio() const { return m_AspectRatio; }
        float GetNearClip() const { return m_NearClip; }
        float GetFarClip() const { return m_FarClip; }

        const glm::mat4& GetProjectionMatrix() const override { return m_ProjectionMatrix; }

        // ---- 视图 ----
        // 站到 position 看向 target（会自动重算 forward）
        void LookAt(const glm::vec3& position,
                    const glm::vec3& target,
                    const glm::vec3& up = glm::vec3(0.0f, 1.0f, 0.0f));

        // 只改位置，方向不变（飞行摄像机常用）
        void SetPosition(const glm::vec3& position);
        // 只改朝向，位置不变
        void SetForward(const glm::vec3& direction);

        // 一次性指定位置 / 朝向 / 上方向（CameraSystem 从 Transform 推导时用）
        void SetView(const glm::vec3& position, const glm::vec3& forward, const glm::vec3& up);

        void Recalculate() override;

    private:
        void UpdateProjection();

        float m_FovDegrees = 60.0f;
        float m_AspectRatio = 16.0f / 9.0f;
        float m_NearClip = 0.1f;
        float m_FarClip = 1000.0f;

        glm::mat4 m_ProjectionMatrix{1.0f};
    };
}
