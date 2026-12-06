#pragma once
// =============================================================================
// Layer：可插拔的应用层。Sandbox 的游戏逻辑、以后的 Editor 面板都用它挂载。
// 生命周期：OnAttach -> [OnUpdate / OnEvent / OnImGuiRender 循环] -> OnDetach
// =============================================================================
#include <string>

#include "GamesEngine/Core/Event.h"

namespace ge
{
    class Layer
    {
    public:
        explicit Layer(std::string name = "Layer");
        virtual ~Layer();

        Layer(const Layer&) = delete;
        Layer& operator=(const Layer&) = delete;

        virtual void OnAttach() {}
        virtual void OnDetach() {}
        virtual void OnUpdate(float deltaTime);
        virtual void OnEvent(Event& event);
        virtual void OnImGuiRender() {}

        const std::string& GetName() const { return m_Name; }

    private:
        std::string m_Name;
    };
}
