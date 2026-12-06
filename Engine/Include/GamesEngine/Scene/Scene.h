#pragma once
// =============================================================================
// Scene：一组实体 + 一组系统。
//
// 默认系统顺序：MovementSystem → TransformSystem → CameraSystem
//   （先积分运动，再算矩阵，最后由矩阵更新摄像机）
// 渲染由阶段 07 的 Renderer 读取组件完成，Scene 本身不调用任何图形 API。
// =============================================================================
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "GamesEngine/ECS/Registry.h"

namespace ge
{
    class System;
    class CameraSystem;

    class Scene
    {
    public:
        explicit Scene(std::string name = "Untitled");
        ~Scene();

        Scene(const Scene&) = delete;
        Scene& operator=(const Scene&) = delete;

        // ---- 实体 ----
        Entity CreateEntity(const std::string& name = "Entity");
        void DestroyEntity(Entity entity);
        void Clear();

        // 建立父子关系（只允许同一场景内、且不成环）
        bool SetParent(Entity child, Entity parent);
        void Unparent(Entity child);

        // ---- 每帧 ----
        void OnUpdate(float deltaTime);
        void OnViewportResize(std::uint32_t width, std::uint32_t height);

        // ---- 系统 ----
        void AddSystem(std::unique_ptr<System> system);

        template <typename T>
        T* GetSystem()
        {
            for (const auto& system : m_Systems)
            {
                if (auto* typed = dynamic_cast<T*>(system.get()))
                {
                    return typed;
                }
            }
            return nullptr;
        }

        const std::vector<std::unique_ptr<System>>& GetSystems() const { return m_Systems; }

        // ---- 访问 ----
        Registry& GetRegistry() { return m_Registry; }
        const Registry& GetRegistry() const { return m_Registry; }

        const std::string& GetName() const { return m_Name; }
        void SetName(std::string name) { m_Name = std::move(name); }

        std::uint32_t GetViewportWidth() const { return m_ViewportWidth; }
        std::uint32_t GetViewportHeight() const { return m_ViewportHeight; }

        Entity GetPrimaryCamera();

    private:
        std::string m_Name;
        Registry m_Registry;
        std::vector<std::unique_ptr<System>> m_Systems;
        CameraSystem* m_CameraSystem = nullptr;

        std::uint32_t m_ViewportWidth = 1280;
        std::uint32_t m_ViewportHeight = 720;
    };
}
