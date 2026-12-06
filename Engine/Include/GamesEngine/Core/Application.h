#pragma once
// =============================================================================
// Application：引擎入口。持有窗口、LayerStack、Timer 和主循环。
// 子类（Sandbox / 以后的 Editor）在构造里 PushLayer 即可。
// =============================================================================
#include <memory>

#include "GamesEngine/Core/LayerStack.h"
#include "GamesEngine/Core/Timer.h"
#include "GamesEngine/Platform/Window.h"

namespace ge
{
    class Application
    {
    public:
        explicit Application(const WindowProps& props = WindowProps{});
        virtual ~Application();

        Application(const Application&) = delete;
        Application& operator=(const Application&) = delete;

        void Run();
        void Close();

        void PushLayer(Layer* layer);
        void PushOverlay(Layer* overlay);

        Window& GetWindow();
        Timer& GetTimer() { return m_Timer; }

        static Application& Get();

    protected:
        // 方便子类在构造函数里访问窗口（窗口在基类构造里已创建）
        bool OnWindowClose(Event& event);

    private:
        void OnEvent(Event& event);

        static Application* s_Instance;

        std::unique_ptr<Window> m_Window;
        LayerStack m_LayerStack;
        Timer m_Timer;
        bool m_Running = true;
    };
}
