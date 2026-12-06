#include "GamesEngine/Scene/Systems/CameraSystem.h"

#include <glm/glm.hpp>

#include "GamesEngine/Scene/Components/CameraComponent.h"
#include "GamesEngine/Scene/Components/TransformComponent.h"

namespace ge
{
    void CameraSystem::SetViewportSize(std::uint32_t width, std::uint32_t height)
    {
        m_ViewportWidth = width;
        m_ViewportHeight = height;
    }

    void CameraSystem::OnUpdate(Registry& registry, float deltaTime)
    {
        (void)deltaTime;

        const float aspect = m_ViewportHeight > 0
                                 ? static_cast<float>(m_ViewportWidth) / static_cast<float>(m_ViewportHeight)
                                 : 16.0f / 9.0f;

        auto view = registry.View<CameraComponent, TransformComponent>();
        view.each([aspect](Entity, CameraComponent& cameraComponent, TransformComponent& transform) {
            const glm::mat4& world = transform.WorldMatrix;

            // 世界矩阵：第 3 列是位置，第 2 列是 +Z，摄像机看向 -Z
            const glm::vec3 position(world[3]);
            glm::vec3 forward(-world[2].x, -world[2].y, -world[2].z);
            glm::vec3 up(world[1].x, world[1].y, world[1].z);

            if (glm::length(forward) > 1.0e-6f)
            {
                forward = glm::normalize(forward);
            }
            if (glm::length(up) > 1.0e-6f)
            {
                up = glm::normalize(up);
            }

            if (!cameraComponent.FixedAspect)
            {
                cameraComponent.Camera.SetAspectRatio(aspect);
            }
            cameraComponent.Camera.SetView(position, forward, up);
        });
    }

    Entity CameraSystem::GetPrimaryCamera(Registry& registry)
    {
        Entity result = NullEntity;
        auto view = registry.View<CameraComponent, TransformComponent>();
        view.each([&result](Entity entity, CameraComponent& cameraComponent, TransformComponent&) {
            if (result == NullEntity && cameraComponent.Primary)
            {
                result = entity;
            }
        });
        return result;
    }
}
