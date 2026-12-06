#pragma once
// =============================================================================
// CameraSystem：把「实体 Transform」同步到「摄像机视图矩阵」
//
// 约定：实体的 -Z 轴方向为摄像机朝向前方（与 OpenGL 一致）。
// 依赖 TransformSystem 先算好 WorldMatrix。
// =============================================================================
#include <cstdint>

#include "GamesEngine/ECS/Registry.h"
#include "GamesEngine/ECS/System.h"

namespace ge
{
    class CameraSystem final : public System
    {
    public:
        const char* GetName() const override { return "CameraSystem"; }
        void OnUpdate(Registry& registry, float deltaTime) override;

        // 由 Scene::OnViewportResize 调用，用于更新宽高比
        void SetViewportSize(std::uint32_t width, std::uint32_t height);

        // 主摄像机（Primary 且带 Transform 的第一个实体），没有则返回 NullEntity
        Entity GetPrimaryCamera(Registry& registry);

    private:
        std::uint32_t m_ViewportWidth = 1280;
        std::uint32_t m_ViewportHeight = 720;
    };
}
