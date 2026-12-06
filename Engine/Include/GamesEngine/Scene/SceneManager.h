#pragma once
// =============================================================================
// SceneManager：场景的创建 / 查找 / 切换。
// 阶段 04 只做内存内管理，磁盘读写交给 SceneSerializer。
// =============================================================================
#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>

namespace ge
{
    class Scene;

    class SceneManager
    {
    public:
        SceneManager() = default;
        ~SceneManager();

        SceneManager(const SceneManager&) = delete;
        SceneManager& operator=(const SceneManager&) = delete;

        // 同名场景已存在时直接返回已有的
        Scene& CreateScene(const std::string& name);

        bool RemoveScene(const std::string& name);

        Scene* FindScene(const std::string& name);
        const Scene* FindScene(const std::string& name) const;

        bool SetActiveScene(const std::string& name);
        Scene* GetActiveScene();
        const std::string& GetActiveSceneName() const { return m_ActiveScene; }

        std::size_t GetSceneCount() const { return m_Scenes.size(); }

    private:
        std::unordered_map<std::string, std::unique_ptr<Scene>> m_Scenes;
        std::string m_ActiveScene;
    };
}
