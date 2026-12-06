#include "GamesEngine/Core/Layer.h"

#include "GamesEngine/Core/Log.h"

namespace ge
{
    Layer::Layer(std::string name) : m_Name(std::move(name)) {}

    Layer::~Layer() = default;

    void Layer::OnUpdate(float deltaTime)
    {
        (void)deltaTime;
    }

    void Layer::OnEvent(Event& event)
    {
        (void)event;
    }
}
