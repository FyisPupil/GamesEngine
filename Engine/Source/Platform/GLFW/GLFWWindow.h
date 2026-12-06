#pragma once
// =============================================================================
// GLFWWindow：Window 的 GLFW 实现（引擎内部使用，不对外暴露）
// 这一层是唯一允许出现 GLFW 类型的地方。以后换 SDL / Win32 只需再写一个实现。
// =============================================================================
#include <string>

#include "GamesEngine/Platform/Window.h"

struct GLFWwindow;

namespace ge
{
    class GLFWWindow final : public Window
    {
    public:
        explicit GLFWWindow(const WindowProps& props);
        ~GLFWWindow() override;

        GLFWWindow(const GLFWWindow&) = delete;
        GLFWWindow& operator=(const GLFWWindow&) = delete;

        void OnUpdate() override;

        std::uint32_t GetWidth() const override { return m_Data.Width; }
        std::uint32_t GetHeight() const override { return m_Data.Height; }
        std::uint32_t GetFramebufferWidth() const override;
        std::uint32_t GetFramebufferHeight() const override;
        float GetAspectRatio() const override;

        void SetVSync(bool enabled) override;
        bool IsVSync() const override { return m_Data.VSync; }

        void SetEventCallback(const EventCallbackFn& callback) override { m_Data.EventCallback = callback; }
        void* GetNativeHandle() const override { return m_Window; }

        void SetTitle(const std::string& title) override;

        bool HasGraphicsContext() const override { return m_HasGraphicsContext; }

    private:
        void Init(const WindowProps& props);
        void Shutdown();
        void SetCallbacks();

        static void OnGlfwError(int code, const char* description);
        static void OnWindowResized(GLFWwindow* window, int width, int height);
        static void OnWindowClosed(GLFWwindow* window);
        static void OnKey(GLFWwindow* window, int key, int scancode, int action, int mods);
        static void OnMouseButton(GLFWwindow* window, int button, int action, int mods);
        static void OnCursorMoved(GLFWwindow* window, double xPos, double yPos);
        static void OnScrolled(GLFWwindow* window, double xOffset, double yOffset);

        static GLFWWindow* From(GLFWwindow* window);

        struct WindowData
        {
            std::string Title;
            std::uint32_t Width = 0;
            std::uint32_t Height = 0;
            bool VSync = true;
            EventCallbackFn EventCallback;
        };

        GLFWwindow* m_Window = nullptr;
        WindowData m_Data;
        bool m_HasGraphicsContext = false;
    };
}
