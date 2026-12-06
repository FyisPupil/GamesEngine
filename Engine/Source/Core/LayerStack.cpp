#include "GamesEngine/Core/LayerStack.h"

#include <algorithm>
#include <cstddef>

namespace ge
{
    LayerStack::~LayerStack()
    {
        for (Layer* layer : m_Layers)
        {
            if (layer != nullptr)
            {
                layer->OnDetach();
                delete layer;
            }
        }
        m_Layers.clear();
    }

    void LayerStack::PushLayer(Layer* layer)
    {
        if (layer == nullptr)
        {
            return;
        }
        m_Layers.insert(m_Layers.begin() + static_cast<std::ptrdiff_t>(m_LayerInsertIndex), layer);
        ++m_LayerInsertIndex;
        layer->OnAttach();
    }

    void LayerStack::PushOverlay(Layer* overlay)
    {
        if (overlay == nullptr)
        {
            return;
        }
        m_Layers.push_back(overlay);
        overlay->OnAttach();
    }

    void LayerStack::PopLayer(Layer* layer)
    {
        const auto it = std::find(m_Layers.begin(), m_Layers.end(), layer);
        if (it != m_Layers.end())
        {
            (*it)->OnDetach();
            m_Layers.erase(it);
            if (m_LayerInsertIndex > 0)
            {
                --m_LayerInsertIndex;
            }
            delete layer;
        }
    }

    void LayerStack::PopOverlay(Layer* overlay)
    {
        const auto it = std::find(m_Layers.begin(), m_Layers.end(), overlay);
        if (it != m_Layers.end())
        {
            (*it)->OnDetach();
            m_Layers.erase(it);
            delete overlay;
        }
    }
}
