#pragma once
// =============================================================================
// Window：窗口抽象。公共头不出现 GLFW 类型，也不出现 GL/VK 类型。
// 具体实现在 Engine/Source/Platform/GLFW/，由 Window::Create 工厂决定。
// =============================================================================
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "GamesEngine/Core/Event.h"

namespace ge
{
    struct WindowProps
    {
        std::string Title = "GamesEngine";
        std::uint32_t Width = 1280;
        std::uint32_t Height = 720;
        bool VSync = true;
        bool Visible = true; // 离屏测试用 false
        // 图形 API 上下文目标版本（阶段 03 用 GLAD 时按此请求）
        int GLMajor = 4;
        int GLMinor = 5;
        bool CreateGraphicsContext = true;
    };

    class Window
    {
    public:
        using EventCallbackFn = std::function<void(Event&)>;

        virtual ~Window() = default;

        virtual void OnUpdate() = 0;

        virtual std::uint32_t GetWidth() const = 0;
        virtual std::uint32_t GetHeight() const = 0;
        // 物理像素尺寸：高 DPI 下与逻辑尺寸不同，viewport 必须用它
        virtual std::uint32_t GetFramebufferWidth() const = 0;
        virtual std::uint32_t GetFramebufferHeight() const = 0;
        virtual float GetAspectRatio() const = 0;

        virtual void SetVSync(bool enabled) = 0;
        virtual bool IsVSync() const = 0;

        virtual void SetEventCallback(const EventCallbackFn& callback) = 0;

        // 供后端/ImGui 等需要原生句柄的场合使用，公共代码不应依赖它的具体类型
        virtual void* GetNativeHandle() const = 0;

        virtual void SetTitle(const std::string& title) = 0;

        // 是否真正创建了图形 API 上下文（GLFW_NO_API 创建的窗口返回 false）
        virtual bool HasGraphicsContext() const = 0;

        static std::unique_ptr<Window> Create(const WindowProps& props = WindowProps{});
    };
}
