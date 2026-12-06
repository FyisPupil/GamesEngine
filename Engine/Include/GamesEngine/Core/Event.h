#pragma once
// =============================================================================
// 事件系统：类型擦除 + 模板派发，不依赖任何图形 API
// 用法：
//     bool OnWindowResize(WindowResizeEvent& e) { ...; return false; }
//     dispatcher.Dispatch<WindowResizeEvent>(BIND_EVENT_FN(OnWindowResize));
// =============================================================================
#include <cstdint>
#include <functional>
#include <string>

namespace ge
{
    enum class EventType : std::uint8_t
    {
        None = 0,
        WindowClose,
        WindowResize,
        WindowFocus,
        WindowLostFocus,
        KeyPressed,
        KeyReleased,
        MouseMoved,
        MouseButtonPressed,
        MouseButtonReleased,
        MouseScrolled
    };

    enum class EventCategory : std::uint32_t
    {
        None = 0,
        Application = 1u << 0,
        Input = 1u << 1,
        Keyboard = 1u << 2,
        Mouse = 1u << 3,
        MouseButton = 1u << 4
    };

    inline EventCategory operator|(EventCategory lhs, EventCategory rhs)
    {
        return static_cast<EventCategory>(static_cast<std::uint32_t>(lhs) | static_cast<std::uint32_t>(rhs));
    }

    class Event
    {
    public:
        virtual ~Event() = default;

        bool Handled = false;

        virtual EventType GetEventType() const = 0;
        virtual const char* GetName() const = 0;
        virtual EventCategory GetCategoryFlags() const = 0;
        virtual std::string ToString() const { return GetName(); }

        bool IsInCategory(EventCategory category) const
        {
            return (static_cast<std::uint32_t>(GetCategoryFlags()) & static_cast<std::uint32_t>(category)) != 0u;
        }
    };

    class EventDispatcher
    {
    public:
        explicit EventDispatcher(Event& event) : m_Event(event) {}

        // 返回 true 表示事件类型匹配（已被处理函数消费）
        template <typename T, typename F>
        bool Dispatch(const F& func)
        {
            if (m_Event.GetEventType() != T::GetStaticType())
            {
                return false;
            }
            m_Event.Handled = func(static_cast<T&>(m_Event)) || m_Event.Handled;
            return true;
        }

    private:
        Event& m_Event;
    };

#define GE_EVENT_CLASS_TYPE(type)                                                     \
    static ::ge::EventType GetStaticType() { return ::ge::EventType::type; }           \
    ::ge::EventType GetEventType() const override { return GetStaticType(); }           \
    const char* GetName() const override { return #type; }

#define GE_EVENT_CLASS_CATEGORY(category)                                              \
    ::ge::EventCategory GetCategoryFlags() const override { return category; }

    // ---------------------------------------------------------------- 窗口事件
    class WindowResizeEvent : public Event
    {
    public:
        WindowResizeEvent(std::uint32_t width, std::uint32_t height) : m_Width(width), m_Height(height) {}

        std::uint32_t GetWidth() const { return m_Width; }
        std::uint32_t GetHeight() const { return m_Height; }

        std::string ToString() const override
        {
            return "WindowResizeEvent: " + std::to_string(m_Width) + ", " + std::to_string(m_Height);
        }

        GE_EVENT_CLASS_TYPE(WindowResize)
        GE_EVENT_CLASS_CATEGORY(EventCategory::Application)

    private:
        std::uint32_t m_Width;
        std::uint32_t m_Height;
    };

    class WindowCloseEvent : public Event
    {
    public:
        WindowCloseEvent() = default;

        GE_EVENT_CLASS_TYPE(WindowClose)
        GE_EVENT_CLASS_CATEGORY(EventCategory::Application)
    };

    // ---------------------------------------------------------------- 键盘事件
    class KeyEvent : public Event
    {
    public:
        int GetKeyCode() const { return m_KeyCode; }

        GE_EVENT_CLASS_CATEGORY(EventCategory::Input | EventCategory::Keyboard)

    protected:
        explicit KeyEvent(int keycode) : m_KeyCode(keycode) {}

        int m_KeyCode;
    };

    class KeyPressedEvent : public KeyEvent
    {
    public:
        KeyPressedEvent(int keycode, int repeatCount) : KeyEvent(keycode), m_RepeatCount(repeatCount) {}

        int GetRepeatCount() const { return m_RepeatCount; }

        std::string ToString() const override
        {
            return "KeyPressedEvent: " + std::to_string(m_KeyCode) + " (" + std::to_string(m_RepeatCount) + " repeats)";
        }

        GE_EVENT_CLASS_TYPE(KeyPressed)

    private:
        int m_RepeatCount;
    };

    class KeyReleasedEvent : public KeyEvent
    {
    public:
        explicit KeyReleasedEvent(int keycode) : KeyEvent(keycode) {}

        std::string ToString() const override { return "KeyReleasedEvent: " + std::to_string(m_KeyCode); }

        GE_EVENT_CLASS_TYPE(KeyReleased)
    };

    // ---------------------------------------------------------------- 鼠标事件
    class MouseMovedEvent : public Event
    {
    public:
        MouseMovedEvent(float x, float y) : m_MouseX(x), m_MouseY(y) {}

        float GetX() const { return m_MouseX; }
        float GetY() const { return m_MouseY; }

        std::string ToString() const override
        {
            return "MouseMovedEvent: " + std::to_string(m_MouseX) + ", " + std::to_string(m_MouseY);
        }

        GE_EVENT_CLASS_TYPE(MouseMoved)
        GE_EVENT_CLASS_CATEGORY(EventCategory::Input | EventCategory::Mouse)

    private:
        float m_MouseX;
        float m_MouseY;
    };

    class MouseScrolledEvent : public Event
    {
    public:
        MouseScrolledEvent(float xOffset, float yOffset) : m_XOffset(xOffset), m_YOffset(yOffset) {}

        float GetXOffset() const { return m_XOffset; }
        float GetYOffset() const { return m_YOffset; }

        std::string ToString() const override
        {
            return "MouseScrolledEvent: " + std::to_string(m_XOffset) + ", " + std::to_string(m_YOffset);
        }

        GE_EVENT_CLASS_TYPE(MouseScrolled)
        GE_EVENT_CLASS_CATEGORY(EventCategory::Input | EventCategory::Mouse)

    private:
        float m_XOffset;
        float m_YOffset;
    };

    class MouseButtonEvent : public Event
    {
    public:
        int GetMouseButton() const { return m_Button; }

        GE_EVENT_CLASS_CATEGORY(EventCategory::Input | EventCategory::Mouse | EventCategory::MouseButton)

    protected:
        explicit MouseButtonEvent(int button) : m_Button(button) {}

        int m_Button;
    };

    class MouseButtonPressedEvent : public MouseButtonEvent
    {
    public:
        explicit MouseButtonPressedEvent(int button) : MouseButtonEvent(button) {}

        std::string ToString() const override { return "MouseButtonPressedEvent: " + std::to_string(m_Button); }

        GE_EVENT_CLASS_TYPE(MouseButtonPressed)
    };

    class MouseButtonReleasedEvent : public MouseButtonEvent
    {
    public:
        explicit MouseButtonReleasedEvent(int button) : MouseButtonEvent(button) {}

        std::string ToString() const override { return "MouseButtonReleasedEvent: " + std::to_string(m_Button); }

        GE_EVENT_CLASS_TYPE(MouseButtonReleased)
    };
}
