#pragma once
// =============================================================================
// ECS 基础设施（基于 EnTT）
//
// 设计取舍：
//   - Entity 直接用 entt::entity（32 位 ID），不额外包一层类：
//     包一层 Entity{Scene*} 的写法在跨场景操作时容易产生悬垂指针，
//     等阶段 05 之后需要「实体句柄 + 场景代际」时再加包装更安全。
//   - Registry 封装 entt::registry，是 ECS 的唯一入口；Scene 和 System 只认
//     Registry，不直接碰 entt::registry（除 Native() 逃生口，仅供高级用法）。
//   - 组件生命周期：注册时自动挂 EntityDestroyed 回调清理（EnTT 自带）。
// =============================================================================
#include <cstdint>
#include <string>
#include <utility>

#include <entt/entt.hpp>

#include "GamesEngine/Core/Assert.h"
#include "GamesEngine/Core/Log.h"
#include "GamesEngine/Scene/Components/NameComponent.h"

namespace ge
{
    using Entity = entt::entity;

    inline constexpr Entity NullEntity = entt::null;

    class Registry
    {
    public:
        Registry() = default;
        ~Registry() = default;

        Registry(const Registry&) = delete;
        Registry& operator=(const Registry&) = delete;

        // ---- 实体生命周期 ----
        Entity CreateEntity(const std::string& name = "Entity")
        {
            const Entity entity = m_Registry.create();
            m_Registry.emplace<NameComponent>(entity, NameComponent{name});
            ++m_EntityCount;
            return entity;
        }

        void DestroyEntity(Entity entity)
        {
            if (IsValid(entity))
            {
                m_Registry.destroy(entity);
                if (m_EntityCount > 0)
                {
                    --m_EntityCount;
                }
            }
        }

        bool IsValid(Entity entity) const
        {
            return entity != NullEntity && m_Registry.valid(entity);
        }

        void Clear()
        {
            m_Registry.clear();
            m_EntityCount = 0;
        }

        // 由 CreateEntity / DestroyEntity 维护；通过 Native() 直接增删实体会让它失准
        std::size_t GetEntityCount() const
        {
            return m_EntityCount;
        }

        // ---- 组件 ----
        template <typename T, typename... Args>
        T& AddComponent(Entity entity, Args&&... args)
        {
            GE_CORE_ASSERT(IsValid(entity));
            GE_CORE_ASSERT(!m_Registry.all_of<T>(entity));
            return m_Registry.emplace<T>(entity, std::forward<Args>(args)...);
        }

        // 不存在就创建（用于「懒添加」场景）
        template <typename T, typename... Args>
        T& GetOrAddComponent(Entity entity, Args&&... args)
        {
            if (m_Registry.all_of<T>(entity))
            {
                return m_Registry.get<T>(entity);
            }
            return m_Registry.emplace<T>(entity, std::forward<Args>(args)...);
        }

        template <typename T>
        T& GetComponent(Entity entity)
        {
            GE_CORE_ASSERT(IsValid(entity));
            GE_CORE_ASSERT(m_Registry.all_of<T>(entity));
            return m_Registry.get<T>(entity);
        }

        template <typename T>
        const T& GetComponent(Entity entity) const
        {
            GE_CORE_ASSERT(IsValid(entity));
            GE_CORE_ASSERT(m_Registry.all_of<T>(entity));
            return m_Registry.get<T>(entity);
        }

        template <typename T>
        bool HasComponent(Entity entity) const
        {
            return IsValid(entity) && m_Registry.all_of<T>(entity);
        }

        // 指针版查询：实体无效或没有该组件时返回 nullptr，便于可选组件
        template <typename T>
        T* TryGetComponent(Entity entity)
        {
            return HasComponent<T>(entity) ? &m_Registry.get<T>(entity) : nullptr;
        }

        template <typename T>
        const T* TryGetComponent(Entity entity) const
        {
            return HasComponent<T>(entity) ? &m_Registry.get<T>(entity) : nullptr;
        }

        template <typename T>
        void RemoveComponent(Entity entity)
        {
            if (HasComponent<T>(entity))
            {
                m_Registry.remove<T>(entity);
            }
        }

        // ---- 视图 ----
        template <typename... T>
        auto View()
        {
            return m_Registry.view<T...>();
        }

        template <typename... T>
        auto View() const
        {
            return m_Registry.view<T...>();
        }

        // 遍历所有实体。EnTT 4 不再提供 view<entt::entity>()，
        // 这里借助「每个实体必定有 NameComponent」的约定筛选。
        template <typename Func>
        void EachEntity(Func&& func) const
        {
            m_Registry.view<NameComponent>().each([&](Entity entity, const NameComponent&) { func(entity); });
        }

        // 高级用法逃生口：需要 EnTT 原生能力（例如 orphan 机制、多组件 try_get）时才用
        entt::registry& Native() { return m_Registry; }
        const entt::registry& Native() const { return m_Registry; }

    private:
        entt::registry m_Registry;
        std::size_t m_EntityCount = 0;
    };
}
