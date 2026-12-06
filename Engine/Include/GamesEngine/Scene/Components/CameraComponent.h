#pragma once
// =============================================================================
// CameraComponent：摄像机参数 + 运行时视图数据
//
// 摄像机朝向来自同实体的 TransformComponent（-Z 为前方），
// CameraSystem 每帧把 Transform 的结果同步到 PerspectiveCamera。
// =============================================================================
#include "GamesEngine/Render/Camera/Camera.h"

namespace ge
{
    struct CameraComponent
    {
        PerspectiveCamera Camera;

        bool Primary = true;      // 场景主摄像机（可能有多个，渲染时取 Primary）
        bool FixedAspect = false; // true 时窗口缩放不改宽高比（离线渲染/缩略图用）

        CameraComponent() = default;
        explicit CameraComponent(float fovDegrees, float nearClip = 0.1f, float farClip = 1000.0f)
            : Camera(fovDegrees, 16.0f / 9.0f, nearClip, farClip)
        {
        }
    };
}
