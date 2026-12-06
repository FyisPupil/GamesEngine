#include "GamesEngine/Scene/Scene.h"

#include "GamesEngine/ECS/System.h"
#include "GamesEngine/Scene/Components/TransformComponent.h"
#include "GamesEngine/Scene/Systems/CameraSystem.h"
#include "GamesEngine/Scene/Systems/MovementSystem.h"
#include "GamesEngine/Scene/Systems/TransformSystem.h"

namespace ge
{
    Scene::Scene(std::string name) : m_Name(std::move(name))
    {
        // 顺序即执行顺序
        AddSystem(std::make_unique<MovementSystem>());
        AddSystem(std::make_unique<TransformSystem>());
        AddSystem(std::make_unique<CameraSystem>());
    }

    Scene::~Scene() = default;

    Entity Scene::CreateEntity(const std::string& name)
    {
        return m_Registry.CreateEntity(name);
    }

    void Scene::DestroyEntity(Entity entity)
    {
        if (!m_Registry.IsValid(entity))
        {
            return;
        }

        // 清掉所有以它为父的实体的父引用，避免悬垂 parent。
        // 注意：不能因为「父实体自己没有 Transform」就跳过——子节点可能挂在一个
        // 纯逻辑实体（无 Transform）下，那种情况反而更需要清理。
        auto view = m_Registry.View<TransformComponent>();
        view.each([entity](Entity, TransformComponent& other) {
            if (other.Parent == entity)
            {
                other.Parent = NullEntity;
                other.Dirty = true;
            }
        });

        m_Registry.DestroyEntity(entity);
    }

    void Scene::Clear()
    {
        m_Registry.Clear();
    }

    bool Scene::SetParent(Entity child, Entity parent)
    {
        if (child == parent || !m_Registry.IsValid(child) || !m_Registry.IsValid(parent))
        {
            return false;
        }

        TransformComponent* childTransform = m_Registry.TryGetComponent<TransformComponent>(child);
        if (childTransform == nullptr)
        {
            childTransform = &m_Registry.AddComponent<TransformComponent>(child);
        }

        // 成环检测：沿 parent 链往上走，遇到 child 就拒绝
        Entity cursor = parent;
        int guard = 0;
        while (cursor != NullEntity && m_Registry.IsValid(cursor) && guard++ < 256)
        {
            const TransformComponent* cursorTransform = m_Registry.TryGetComponent<TransformComponent>(cursor);
            if (cursorTransform == nullptr)
            {
                break;
            }
            if (cursorTransform->Parent == child)
            {
                return false;
            }
            cursor = cursorTransform->Parent;
        }

        childTransform->Parent = parent;
        childTransform->Dirty = true;
        return true;
    }

    void Scene::Unparent(Entity child)
    {
        if (auto* transform = m_Registry.TryGetComponent<TransformComponent>(child))
        {
            transform->Parent = NullEntity;
            transform->Dirty = true;
        }
    }

    void Scene::OnUpdate(float deltaTime)
    {
        for (const auto& system : m_Systems)
        {
            system->OnUpdate(m_Registry, deltaTime);
        }
    }

    void Scene::OnViewportResize(std::uint32_t width, std::uint32_t height)
    {
        if (width == 0 || height == 0)
        {
            return;
        }

        m_ViewportWidth = width;
        m_ViewportHeight = height;

        if (m_CameraSystem != nullptr)
        {
            m_CameraSystem->SetViewportSize(width, height);
        }
    }

    void Scene::AddSystem(std::unique_ptr<System> system)
    {
        if (system == nullptr)
        {
            return;
        }

        if (auto* cameraSystem = dynamic_cast<CameraSystem*>(system.get()))
        {
            m_CameraSystem = cameraSystem;
            cameraSystem->SetViewportSize(m_ViewportWidth, m_ViewportHeight);
        }

        m_Systems.push_back(std::move(system));
    }

    Entity Scene::GetPrimaryCamera()
    {
        if (m_CameraSystem == nullptr)
        {
            return NullEntity;
        }
        return m_CameraSystem->GetPrimaryCamera(m_Registry);
    }
}
