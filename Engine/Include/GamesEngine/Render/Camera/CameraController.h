#pragma once
// =============================================================================
// CameraController：飞行摄像机控制器（状态机，不持有摄像机对象）
//
// 它只维护「位置 + yaw/pitch」并读取输入，输出可以直接写进 ECS：
//     controller.OnUpdate(dt);
//     transform.Position = controller.GetPosition();
//     transform.Rotation = controller.GetEulerRotations();  // 度，YXZ
//     transform.Dirty = true;
// 这样 Render 层不依赖 Scene 层，方向依赖不会颠倒。
// =============================================================================
#include <glm/glm.hpp>

namespace ge
{
    class CameraController
    {
    public:
        CameraController() = default;
        explicit CameraController(const glm::vec3& position);

        // 每帧调用；内部轮询 Input（WASD 移动、Shift 加速、Ctrl 减速、鼠标视角）
        // 鼠标视角：光标锁定（F1）或按住鼠标右键拖动时生效
        void OnUpdate(float deltaTime);

        // 直接施加像素位移（供测试与外部输入源使用，不经过 Input）
        void AddMouseDelta(float deltaX, float deltaY);

        const glm::vec3& GetPosition() const { return m_Position; }
        void SetPosition(const glm::vec3& position) { m_Position = position; }

        // 由 yaw/pitch 得到的单位前向量
        glm::vec3 GetForward() const;

        // 可直接写入 TransformComponent::Rotation（欧拉角，度，YXZ 顺序）
        glm::vec3 GetEulerRotations() const;

        void SetYawPitch(float yawDegrees, float pitchDegrees);
        void SyncFromForward(const glm::vec3& forward);

        float GetYaw() const { return m_Yaw; }
        float GetPitch() const { return m_Pitch; }

        void SetMoveSpeed(float unitsPerSecond) { m_MoveSpeed = unitsPerSecond; }
        float GetMoveSpeed() const { return m_MoveSpeed; }

        void SetMouseSensitivity(float degreesPerPixel) { m_MouseSensitivity = degreesPerPixel; }
        float GetMouseSensitivity() const { return m_MouseSensitivity; }

    private:
        glm::vec3 m_Position{0.0f, 1.0f, 5.0f};
        float m_Yaw = -90.0f; // -90：朝 -Z 看
        float m_Pitch = 0.0f;
        float m_MoveSpeed = 6.0f;
        float m_MouseSensitivity = 0.12f;

        bool m_FirstMouseSample = true;
        float m_LastMouseX = 0.0f;
        float m_LastMouseY = 0.0f;
    };
}
