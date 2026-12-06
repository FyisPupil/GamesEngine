#include "GamesEngine/Platform/Input.h"

// 只用 GLFW 的输入接口，不需要它引入系统 GL 头
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace ge
{
    namespace
    {
        GLFWwindow* CurrentWindow()
        {
            return glfwGetCurrentContext();
        }

        bool s_CursorLocked = false;
    }

    bool Input::IsKeyPressed(Key keycode)
    {
        GLFWwindow* window = CurrentWindow();
        if (window == nullptr)
        {
            return false;
        }
        const int state = glfwGetKey(window, static_cast<int>(keycode));
        return state == GLFW_PRESS || state == GLFW_REPEAT;
    }

    bool Input::IsMouseButtonPressed(Mouse button)
    {
        GLFWwindow* window = CurrentWindow();
        if (window == nullptr)
        {
            return false;
        }
        return glfwGetMouseButton(window, static_cast<int>(button)) == GLFW_PRESS;
    }

    std::pair<float, float> Input::GetMousePosition()
    {
        GLFWwindow* window = CurrentWindow();
        if (window == nullptr)
        {
            return {0.0f, 0.0f};
        }

        double x = 0.0;
        double y = 0.0;
        glfwGetCursorPos(window, &x, &y);
        return {static_cast<float>(x), static_cast<float>(y)};
    }

    float Input::GetMouseX()
    {
        return GetMousePosition().first;
    }

    float Input::GetMouseY()
    {
        return GetMousePosition().second;
    }

    void Input::SetCursorMode(bool locked)
    {
        GLFWwindow* window = CurrentWindow();
        if (window == nullptr)
        {
            return;
        }
        s_CursorLocked = locked;
        glfwSetInputMode(window, GLFW_CURSOR, locked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    }

    bool Input::IsCursorLocked()
    {
        return s_CursorLocked;
    }
}
