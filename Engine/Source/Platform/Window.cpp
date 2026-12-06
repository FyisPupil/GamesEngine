#include "GamesEngine/Platform/Window.h"

#include "Platform/GLFW/GLFWWindow.h"

namespace ge
{
    std::unique_ptr<Window> Window::Create(const WindowProps& props)
    {
        // 目前只有 GLFW 实现；阶段 03 以后可以按平台/图形 API 选择不同实现
        return std::make_unique<GLFWWindow>(props);
    }
}
