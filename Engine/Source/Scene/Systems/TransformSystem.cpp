#include "GamesEngine/Scene/Systems/TransformSystem.h"

#include <unordered_map>

#include "GamesEngine/Scene/Components/TransformComponent.h"

namespace ge
{
    namespace
    {
        constexpr int kMaxHierarchyDepth = 64;

        const glm::mat4& ResolveWorldMatrix(Registry& registry,
                                            Entity entity,
                                            std::unordered_map<Entity, glm::mat4>& cache,
                                            int depth)
        {
            const auto cached = cache.find(entity);
            if (cached != cache.end())
            {
                return cached->second;
            }

            static const glm::mat4 identity(1.0f);

            TransformComponent* transform = registry.TryGetComponent<TransformComponent>(entity);
            if (transform == nullptr || depth > kMaxHierarchyDepth)
            {
                return identity;
            }

            glm::mat4 world = transform->LocalMatrix;
            if (transform->Parent != NullEntity && registry.IsValid(transform->Parent))
            {
                world = ResolveWorldMatrix(registry, transform->Parent, cache, depth + 1) * world;
            }

            return cache.emplace(entity, world).first->second;
        }
    }

    void TransformSystem::OnUpdate(Registry& registry, float deltaTime)
    {
        (void)deltaTime;

        auto view = registry.View<TransformComponent>();

        // 1) 脏的局部矩阵重算（没标脏的直接复用上一帧结果）
        view.each([](Entity, TransformComponent& transform) {
            if (transform.Dirty)
            {
                transform.LocalMatrix = transform.ComputeLocalMatrix();
                transform.Dirty = false;
            }
        });

        // 2) 世界矩阵（带缓存，父子链只算一次）
        std::unordered_map<Entity, glm::mat4> cache;
        cache.reserve(registry.GetEntityCount());
        view.each([&](Entity entity, TransformComponent& transform) {
            transform.WorldMatrix = ResolveWorldMatrix(registry, entity, cache, 0);
        });
    }
}
