#include "GamesEngine/Scene/SceneManager.h"

#include "GamesEngine/Core/Log.h"
#include "GamesEngine/Scene/Scene.h"

namespace ge
{
    SceneManager::~SceneManager() = default;

    Scene& SceneManager::CreateScene(const std::string& name)
    {
        const auto existing = m_Scenes.find(name);
        if (existing != m_Scenes.end())
        {
            return *existing->second;
        }

        auto scene = std::make_unique<Scene>(name);
        Scene& reference = *scene;
        m_Scenes.emplace(name, std::move(scene));

        if (m_ActiveScene.empty())
        {
            m_ActiveScene = name;
        }

        GE_CORE_INFO("场景已创建：{0}（共 {1} 个）", name, m_Scenes.size());
        return reference;
    }

    bool SceneManager::RemoveScene(const std::string& name)
    {
        const auto iterator = m_Scenes.find(name);
        if (iterator == m_Scenes.end())
        {
            return false;
        }

        m_Scenes.erase(iterator);
        if (m_ActiveScene == name)
        {
            m_ActiveScene = m_Scenes.empty() ? std::string() : m_Scenes.begin()->first;
        }
        return true;
    }

    Scene* SceneManager::FindScene(const std::string& name)
    {
        const auto iterator = m_Scenes.find(name);
        return iterator != m_Scenes.end() ? iterator->second.get() : nullptr;
    }

    const Scene* SceneManager::FindScene(const std::string& name) const
    {
        const auto iterator = m_Scenes.find(name);
        return iterator != m_Scenes.end() ? iterator->second.get() : nullptr;
    }

    bool SceneManager::SetActiveScene(const std::string& name)
    {
        if (m_Scenes.find(name) == m_Scenes.end())
        {
            GE_CORE_WARN("切换到不存在的场景：{0}", name);
            return false;
        }
        m_ActiveScene = name;
        return true;
    }

    Scene* SceneManager::GetActiveScene()
    {
        return m_ActiveScene.empty() ? nullptr : FindScene(m_ActiveScene);
    }
}
