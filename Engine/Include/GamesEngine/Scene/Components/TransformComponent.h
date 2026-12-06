#pragma once
// =============================================================================
// TransformComponent：位置 / 旋转（欧拉角，度）/ 缩放 + 父子关系
//
// LocalMatrix 由 TransformSystem 每帧根据 TRS 计算；
// WorldMatrix = ParentWorld * Local，没有父实体时等于 Local。
// =============================================================================
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "GamesEngine/ECS/Registry.h"

namespace ge
{
    struct TransformComponent
    {
        glm::vec3 Position{0.0f};
        glm::vec3 Rotation{0.0f}; // 欧拉角，度，顺序 YXZ
        glm::vec3 Scale{1.0f};

        Entity Parent = NullEntity;

        glm::mat4 LocalMatrix{1.0f};
        glm::mat4 WorldMatrix{1.0f};

        // 只改 TRS 时置脏；TransformSystem 会依次重算局部与世界矩阵
        bool Dirty = true;

        glm::vec3 GetWorldPosition() const { return glm::vec3(WorldMatrix[3]); }

        glm::mat4 ComputeLocalMatrix() const
        {
            glm::mat4 transform(1.0f);
            transform = glm::translate(transform, Position);
            transform = glm::rotate(transform, glm::radians(Rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
            transform = glm::rotate(transform, glm::radians(Rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
            transform = glm::rotate(transform, glm::radians(Rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
            transform = glm::scale(transform, Scale);
            return transform;
        }

        // 设置本地变换并标脏
        void SetTransform(const glm::vec3& position, const glm::vec3& rotation, const glm::vec3& scale)
        {
            Position = position;
            Rotation = rotation;
            Scale = scale;
            Dirty = true;
        }
    };
}
