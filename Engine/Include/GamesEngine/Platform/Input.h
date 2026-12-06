#pragma once
// =============================================================================
// Input：轮询式输入查询（事件系统之外的补充，适合 WASD/鼠标视角这类每帧查询）
// 键码使用 Engine 自己的 Key / Mouse，不暴露 GLFW。
// =============================================================================
#include <utility>

#include "GamesEngine/Core/KeyCodes.h"

namespace ge
{
    class Input
    {
    public:
        static bool IsKeyPressed(Key keycode);
        static bool IsMouseButtonPressed(Mouse button);

        static std::pair<float, float> GetMousePosition();
        static float GetMouseX();
        static float GetMouseY();

        // 鼠标锁定（摄像机视角控制用）
        static void SetCursorMode(bool locked);
        static bool IsCursorLocked();
    };
}
