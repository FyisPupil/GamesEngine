#include "Platform/GLFW/GLFWWindow.h"

#include <stdexcept>

// 窗口创建不需要系统 GL 头；GL 函数一律通过 GLLoader 加载
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#if defined(_WIN32)
#include <windows.h>
#endif

#include "GamesEngine/Core/Log.h"

namespace ge
{
    namespace
    {
        int s_GlfwRefCount = 0;

        // 让窗口按物理像素创建，避免 Windows 把整个窗口按 DPI 缩放导致画面发虚。
        // 必须在 glfwInit() 之前调用；失败（已被 manifest 设定）时静默忽略。
        void EnableHighDpiAwareness()
        {
#if defined(_WIN32)
            static bool s_Applied = false;
            if (s_Applied)
            {
                return;
            }
            s_Applied = true;

            using SetDpiAwarenessContextFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);

            const HMODULE user32 = ::GetModuleHandleW(L"user32.dll");
            if (user32 != nullptr)
            {
                const auto setContext = reinterpret_cast<SetDpiAwarenessContextFn>(
                    ::GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
                // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 == (HANDLE)-4
                if (setContext != nullptr &&
                    setContext(reinterpret_cast<DPI_AWARENESS_CONTEXT>(static_cast<INT_PTR>(-4))) != FALSE)
                {
                    return;
                }
            }

            ::SetProcessDPIAware(); // Win7 及以上都有的兜底
#endif
        }

        void EnsureGlfwInitialized()
        {
            if (s_GlfwRefCount++ == 0)
            {
                EnableHighDpiAwareness();
                glfwSetErrorCallback(&GLFWWindow::OnGlfwError); // 先设回调，初始化失败也能看到原因
                if (!glfwInit())
                {
                    throw std::runtime_error("glfwInit() 失败");
                }
            }
        }

        void ReleaseGlfw()
        {
            if (--s_GlfwRefCount <= 0)
            {
                glfwTerminate();
                s_GlfwRefCount = 0;
            }
        }

        const char* GlfwErrorString(int code)
        {
            switch (code)
            {
            case GLFW_NOT_INITIALIZED: return "GLFW_NOT_INITIALIZED";
            case GLFW_NO_CURRENT_CONTEXT: return "GLFW_NO_CURRENT_CONTEXT";
            case GLFW_INVALID_ENUM: return "GLFW_INVALID_ENUM";
            case GLFW_INVALID_VALUE: return "GLFW_INVALID_VALUE";
            case GLFW_OUT_OF_MEMORY: return "GLFW_OUT_OF_MEMORY";
            case GLFW_API_UNAVAILABLE: return "GLFW_API_UNAVAILABLE";
            case GLFW_VERSION_UNAVAILABLE: return "GLFW_VERSION_UNAVAILABLE";
            case GLFW_PLATFORM_ERROR: return "GLFW_PLATFORM_ERROR";
            case GLFW_FORMAT_UNAVAILABLE: return "GLFW_FORMAT_UNAVAILABLE";
            default: return "GLFW_UNKNOWN_ERROR";
            }
        }
    }

    GLFWWindow::GLFWWindow(const WindowProps& props)
    {
        Init(props);
    }

    GLFWWindow::~GLFWWindow()
    {
        Shutdown();
    }

    void GLFWWindow::Init(const WindowProps& props)
    {
        m_Data.Title = props.Title;
        m_Data.Width = props.Width;
        m_Data.Height = props.Height;
        m_Data.VSync = props.VSync;

        EnsureGlfwInitialized();

        glfwWindowHint(GLFW_VISIBLE, props.Visible ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

        if (props.CreateGraphicsContext)
        {
            glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, props.GLMajor);
            glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, props.GLMinor);
            // OpenGL 4.x 必须 core profile（计划阶段 06 只使用 core 特性）
            glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
            glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_FALSE);
        }
        else
        {
            glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        }

        // 逐级回退：显卡不支持 4.5 时退到 4.2 / 3.3，而不是直接崩掉
        std::vector<std::pair<int, int>> candidates;
        if (props.CreateGraphicsContext)
        {
            candidates.emplace_back(props.GLMajor, props.GLMinor);
            candidates.emplace_back(4, 2);
            candidates.emplace_back(3, 3);
        }
        else
        {
            candidates.emplace_back(0, 0);
        }

        std::string lastError;
        for (const auto& [major, minor] : candidates)
        {
            if (props.CreateGraphicsContext && (major != props.GLMajor || minor != props.GLMinor))
            {
                glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, major);
                glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, minor);
                GE_CORE_WARN("回退尝试 OpenGL {0}.{1} 上下文", major, minor);
            }

            m_Window = glfwCreateWindow(static_cast<int>(m_Data.Width), static_cast<int>(m_Data.Height),
                                        m_Data.Title.c_str(), nullptr, nullptr);
            if (m_Window != nullptr)
            {
                break;
            }
        }

        if (m_Window == nullptr)
        {
            ReleaseGlfw();
            throw std::runtime_error("glfwCreateWindow() 失败：没有可用的 OpenGL 上下文");
        }

        glfwMakeContextCurrent(m_Window);
        glfwSetWindowUserPointer(m_Window, this);
        m_HasGraphicsContext = props.CreateGraphicsContext;
        SetVSync(m_Data.VSync);
        SetCallbacks();

        if (props.CreateGraphicsContext)
        {
            const int major = glfwGetWindowAttrib(m_Window, GLFW_CONTEXT_VERSION_MAJOR);
            const int minor = glfwGetWindowAttrib(m_Window, GLFW_CONTEXT_VERSION_MINOR);
            GE_CORE_INFO("OpenGL 上下文已创建：{0}.{1} core profile", major, minor);
        }
        else
        {
            GE_CORE_INFO("创建无图形上下文窗口（GLFW_NO_API）");
        }

        GE_CORE_INFO("窗口尺寸：逻辑 {0}x{1} / 帧缓冲 {2}x{3}（高 DPI 下两者可能不同）",
                     GetWidth(), GetHeight(), GetFramebufferWidth(), GetFramebufferHeight());
    }

    void GLFWWindow::SetCallbacks()
    {
        glfwSetWindowSizeCallback(m_Window, &GLFWWindow::OnWindowResized);
        glfwSetWindowCloseCallback(m_Window, &GLFWWindow::OnWindowClosed);
        glfwSetKeyCallback(m_Window, &GLFWWindow::OnKey);
        glfwSetMouseButtonCallback(m_Window, &GLFWWindow::OnMouseButton);
        glfwSetCursorPosCallback(m_Window, &GLFWWindow::OnCursorMoved);
        glfwSetScrollCallback(m_Window, &GLFWWindow::OnScrolled);
    }

    void GLFWWindow::Shutdown()
    {
        if (m_Window != nullptr)
        {
            glfwDestroyWindow(m_Window);
            m_Window = nullptr;
            ReleaseGlfw();
        }
    }

    void GLFWWindow::OnUpdate()
    {
        glfwPollEvents();

        // 有 GL 上下文时交换前后缓冲：这样 VSync 才真正生效，
        // 主循环不会以几十万 FPS 空转（阶段 06 之后这里由 Renderer 负责 Present）
        if (m_HasGraphicsContext && m_Window != nullptr)
        {
            glfwSwapBuffers(m_Window);
        }
    }

    float GLFWWindow::GetAspectRatio() const
    {
        const std::uint32_t width = GetFramebufferWidth();
        const std::uint32_t height = GetFramebufferHeight();
        if (height == 0)
        {
            return 1.0f;
        }
        return static_cast<float>(width) / static_cast<float>(height);
    }

    std::uint32_t GLFWWindow::GetFramebufferWidth() const
    {
        int width = 0;
        int height = 0;
        if (m_Window != nullptr)
        {
            glfwGetFramebufferSize(m_Window, &width, &height);
        }
        return width > 0 ? static_cast<std::uint32_t>(width) : m_Data.Width;
    }

    std::uint32_t GLFWWindow::GetFramebufferHeight() const
    {
        int width = 0;
        int height = 0;
        if (m_Window != nullptr)
        {
            glfwGetFramebufferSize(m_Window, &width, &height);
        }
        return height > 0 ? static_cast<std::uint32_t>(height) : m_Data.Height;
    }

    void GLFWWindow::SetVSync(bool enabled)
    {
        m_Data.VSync = enabled;
        if (m_Window != nullptr)
        {
            glfwSwapInterval(enabled ? 1 : 0);
        }
    }

    void GLFWWindow::SetTitle(const std::string& title)
    {
        m_Data.Title = title;
        if (m_Window != nullptr)
        {
            glfwSetWindowTitle(m_Window, title.c_str());
        }
    }

    GLFWWindow* GLFWWindow::From(GLFWwindow* window)
    {
        return static_cast<GLFWWindow*>(glfwGetWindowUserPointer(window));
    }

    void GLFWWindow::OnGlfwError(int code, const char* description)
    {
        GE_CORE_ERROR("GLFW 错误 [{0}]: {1}", GlfwErrorString(code), description != nullptr ? description : "(null)");
    }

    void GLFWWindow::OnWindowResized(GLFWwindow* window, int width, int height)
    {
        GLFWWindow* self = From(window);
        if (self == nullptr)
        {
            return;
        }

        self->m_Data.Width = static_cast<std::uint32_t>(width);
        self->m_Data.Height = static_cast<std::uint32_t>(height);

        if (self->m_Data.EventCallback)
        {
            WindowResizeEvent event(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height));
            self->m_Data.EventCallback(event);
        }
    }

    void GLFWWindow::OnWindowClosed(GLFWwindow* window)
    {
        GLFWWindow* self = From(window);
        if (self == nullptr || !self->m_Data.EventCallback)
        {
            return;
        }

        WindowCloseEvent event;
        self->m_Data.EventCallback(event);
    }

    void GLFWWindow::OnKey(GLFWwindow* window, int key, int scancode, int action, int mods)
    {
        (void)scancode;
        (void)mods;

        GLFWWindow* self = From(window);
        if (self == nullptr || !self->m_Data.EventCallback)
        {
            return;
        }

        if (action == GLFW_PRESS)
        {
            KeyPressedEvent event(key, 0);
            self->m_Data.EventCallback(event);
        }
        else if (action == GLFW_REPEAT)
        {
            KeyPressedEvent event(key, 1);
            self->m_Data.EventCallback(event);
        }
        else if (action == GLFW_RELEASE)
        {
            KeyReleasedEvent event(key);
            self->m_Data.EventCallback(event);
        }
    }

    void GLFWWindow::OnMouseButton(GLFWwindow* window, int button, int action, int mods)
    {
        (void)mods;

        GLFWWindow* self = From(window);
        if (self == nullptr || !self->m_Data.EventCallback)
        {
            return;
        }

        if (action == GLFW_PRESS)
        {
            MouseButtonPressedEvent event(button);
            self->m_Data.EventCallback(event);
        }
        else if (action == GLFW_RELEASE)
        {
            MouseButtonReleasedEvent event(button);
            self->m_Data.EventCallback(event);
        }
    }

    void GLFWWindow::OnCursorMoved(GLFWwindow* window, double xPos, double yPos)
    {
        GLFWWindow* self = From(window);
        if (self == nullptr || !self->m_Data.EventCallback)
        {
            return;
        }

        MouseMovedEvent event(static_cast<float>(xPos), static_cast<float>(yPos));
        self->m_Data.EventCallback(event);
    }

    void GLFWWindow::OnScrolled(GLFWwindow* window, double xOffset, double yOffset)
    {
        GLFWWindow* self = From(window);
        if (self == nullptr || !self->m_Data.EventCallback)
        {
            return;
        }

        MouseScrolledEvent event(static_cast<float>(xOffset), static_cast<float>(yOffset));
        self->m_Data.EventCallback(event);
    }
}
