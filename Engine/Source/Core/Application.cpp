#include "GamesEngine/Core/Application.h"

#include "GamesEngine/Core/Assert.h"
#include "GamesEngine/Core/Log.h"
#include "GamesEngine/Platform/GraphicsContext.h"
#include "GamesEngine/Platform/Input.h"

namespace ge
{
    Application* Application::s_Instance = nullptr;

    Application::Application(const WindowProps& props)
    {
        GE_CORE_ASSERT(s_Instance == nullptr);
        s_Instance = this;

        Log::Init();
        GE_CORE_INFO("GamesEngine 启动中……");

        m_Window = Window::Create(props);
        m_Window->SetEventCallback([this](Event& event) { OnEvent(event); });

        GE_CORE_INFO("窗口就绪：{0}x{1}", m_Window->GetWidth(), m_Window->GetHeight());

        // 窗口带 GL 上下文时，加载 OpenGL 函数并打印驱动信息
        if (m_Window->HasGraphicsContext())
        {
            if (!GraphicsContext::Initialize())
            {
                GE_CORE_ERROR("图形上下文初始化失败：OpenGL 函数加载不完整");
            }
        }
    }

    Application::~Application()
    {
        // 先清空层（会在 logger 仍可用时调用 OnDetach），再销毁窗口
        while (m_LayerStack.begin() != m_LayerStack.end())
        {
            m_LayerStack.PopLayer(*m_LayerStack.begin());
        }

        GraphicsContext::Shutdown();
        m_Window.reset();
        GE_CORE_INFO("GamesEngine 关闭");
        Log::Shutdown();

        if (s_Instance == this)
        {
            s_Instance = nullptr;
        }
    }

    void Application::Run()
    {
        GE_CORE_INFO("进入主循环（ESC 退出）");

        while (m_Running)
        {
            m_Timer.Tick();
            const float deltaTime = m_Timer.GetDeltaTime();

            for (Layer* layer : m_LayerStack)
            {
                layer->OnUpdate(deltaTime);
            }

            m_Window->OnUpdate();
        }

        GE_CORE_INFO("退出主循环，总帧数 {0}，耗时 {1:.2f}s", m_Timer.GetFrameCount(), m_Timer.GetElapsedTime());
    }

    void Application::Close()
    {
        m_Running = false;
    }

    void Application::PushLayer(Layer* layer)
    {
        m_LayerStack.PushLayer(layer);
        if (layer != nullptr)
        {
            GE_CORE_INFO("挂载 Layer：{0}", layer->GetName());
        }
    }

    void Application::PushOverlay(Layer* overlay)
    {
        m_LayerStack.PushOverlay(overlay);
        if (overlay != nullptr)
        {
            GE_CORE_INFO("挂载 Overlay：{0}", overlay->GetName());
        }
    }

    Window& Application::GetWindow()
    {
        return *m_Window;
    }

    Application& Application::Get()
    {
        GE_CORE_ASSERT(s_Instance != nullptr);
        return *s_Instance;
    }

    bool Application::OnWindowClose(Event& event)
    {
        (void)event;
        m_Running = false;
        return true;
    }

    void Application::OnEvent(Event& event)
    {
        EventDispatcher dispatcher(event);
        dispatcher.Dispatch<WindowCloseEvent>([this](WindowCloseEvent& e) { return OnWindowClose(e); });

        // 事件从最上层（Overlay）往下传，高层优先拦截
        for (auto it = m_LayerStack.end(); it != m_LayerStack.begin();)
        {
            --it;
            (*it)->OnEvent(event);
            if (event.Handled)
            {
                break;
            }
        }
    }
}
