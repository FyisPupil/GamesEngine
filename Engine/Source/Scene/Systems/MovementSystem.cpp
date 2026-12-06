#include "GamesEngine/Scene/Systems/MovementSystem.h"

#include "GamesEngine/Scene/Components/TransformComponent.h"
#include "GamesEngine/Scene/Components/VelocityComponent.h"

namespace ge
{
    void MovementSystem::OnUpdate(Registry& registry, float deltaTime)
    {
        if (deltaTime <= 0.0f)
        {
            return;
        }

        auto view = registry.View<TransformComponent, VelocityComponent>();
        view.each([deltaTime](Entity, TransformComponent& transform, VelocityComponent& velocity) {
            if (velocity.Linear == glm::vec3(0.0f) && velocity.AngularDegrees == glm::vec3(0.0f))
            {
                return;
            }

            transform.Position += velocity.Linear * deltaTime;
            transform.Rotation += velocity.AngularDegrees * deltaTime;
            transform.Dirty = true;
        });
    }
}
