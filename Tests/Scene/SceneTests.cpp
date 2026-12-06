#include <gtest/gtest.h>

#include <cmath>

#include "GamesEngine/ECS/System.h"
#include "GamesEngine/Scene/Components/CameraComponent.h"
#include "GamesEngine/Scene/Components/TransformComponent.h"
#include "GamesEngine/Scene/Components/VelocityComponent.h"
#include "GamesEngine/Scene/Scene.h"
#include "GamesEngine/Scene/SceneManager.h"

TEST(SceneTests, DefaultSystemsRunInExpectedOrder)
{
    ge::Scene scene;
    ASSERT_EQ(scene.GetSystems().size(), 3u);
    EXPECT_STREQ(scene.GetSystems()[0]->GetName(), "MovementSystem");
    EXPECT_STREQ(scene.GetSystems()[1]->GetName(), "TransformSystem");
    EXPECT_STREQ(scene.GetSystems()[2]->GetName(), "CameraSystem");
}

TEST(SceneTests, SetParentRejectsCyclesAndSelfParenting)
{
    ge::Scene scene;
    const ge::Entity a = scene.CreateEntity("A");
    const ge::Entity b = scene.CreateEntity("B");

    EXPECT_FALSE(scene.SetParent(a, a));  // 自环
    EXPECT_TRUE(scene.SetParent(b, a));   // b 的父是 a
    EXPECT_FALSE(scene.SetParent(a, b));  // a 的父变成 b 会成环
}

TEST(SceneTests, ChildWorldPositionFollowsParentAfterUpdate)
{
    ge::Scene scene;
    const ge::Entity parent = scene.CreateEntity("Parent");
    auto& parentTransform = scene.GetRegistry().AddComponent<ge::TransformComponent>(parent);
    parentTransform.Position = {2.0f, 0.0f, 0.0f};
    parentTransform.Dirty = true;

    const ge::Entity child = scene.CreateEntity("Child");
    auto& childTransform = scene.GetRegistry().AddComponent<ge::TransformComponent>(child);
    childTransform.Position = {0.0f, 1.0f, 0.0f};
    childTransform.Dirty = true;

    ASSERT_TRUE(scene.SetParent(child, parent));
    scene.OnUpdate(0.016f);

    const glm::vec3 world = scene.GetRegistry().GetComponent<ge::TransformComponent>(child).GetWorldPosition();
    EXPECT_NEAR(world.x, 2.0f, 1.0e-5f);
    EXPECT_NEAR(world.y, 1.0f, 1.0e-5f);
    EXPECT_NEAR(world.z, 0.0f, 1.0e-5f);
}

TEST(SceneTests, CameraSystemDerivesViewFromTransform)
{
    ge::Scene scene;
    scene.OnViewportResize(800, 600);

    const ge::Entity cameraEntity = scene.CreateEntity("Camera");
    auto& transform = scene.GetRegistry().AddComponent<ge::TransformComponent>(cameraEntity);
    transform.Position = {1.0f, 2.0f, 3.0f};
    transform.Rotation = {0.0f, 0.0f, 0.0f};
    transform.Dirty = true;

    auto& cameraComponent = scene.GetRegistry().AddComponent<ge::CameraComponent>(cameraEntity, 60.0f, 0.1f, 100.0f);

    scene.OnUpdate(0.016f);

    EXPECT_EQ(cameraComponent.Camera.GetPosition(), glm::vec3(1.0f, 2.0f, 3.0f));
    EXPECT_NEAR(cameraComponent.Camera.GetForward().z, -1.0f, 1.0e-5f);
    EXPECT_NEAR(cameraComponent.Camera.GetForward().x, 0.0f, 1.0e-5f);
    EXPECT_NEAR(cameraComponent.Camera.GetAspectRatio(), 800.0f / 600.0f, 1.0e-6f);

    EXPECT_EQ(scene.GetPrimaryCamera(), cameraEntity);
}

TEST(SceneTests, CameraFollowsEntityRotation)
{
    ge::Scene scene;

    const ge::Entity cameraEntity = scene.CreateEntity("Camera");
    auto& transform = scene.GetRegistry().AddComponent<ge::TransformComponent>(cameraEntity);
    transform.Rotation = {0.0f, 90.0f, 0.0f}; // 绕 Y 转 90 度：-Z 变成 -X
    transform.Dirty = true;

    auto& cameraComponent = scene.GetRegistry().AddComponent<ge::CameraComponent>(cameraEntity);

    scene.OnUpdate(0.016f);

    // 绕 Y +90 度后，本地 -Z 在世界上是 -X 方向
    EXPECT_NEAR(cameraComponent.Camera.GetForward().x, -1.0f, 1.0e-4f);
    EXPECT_NEAR(cameraComponent.Camera.GetForward().z, 0.0f, 1.0e-4f);
}

TEST(SceneTests, FixedAspectCameraIgnoresViewportResize)
{
    ge::Scene scene;

    const ge::Entity cameraEntity = scene.CreateEntity("Camera");
    scene.GetRegistry().AddComponent<ge::TransformComponent>(cameraEntity);
    auto& cameraComponent = scene.GetRegistry().AddComponent<ge::CameraComponent>(cameraEntity);
    cameraComponent.FixedAspect = true;
    cameraComponent.Camera.SetAspectRatio(2.0f);

    scene.OnUpdate(0.016f);
    scene.OnViewportResize(640, 480);
    scene.OnUpdate(0.016f);

    EXPECT_NEAR(cameraComponent.Camera.GetAspectRatio(), 2.0f, 1.0e-6f);
}

TEST(SceneTests, MovementSystemIntegratesVelocity)
{
    ge::Scene scene;

    const ge::Entity entity = scene.CreateEntity("Mover");
    auto& transform = scene.GetRegistry().AddComponent<ge::TransformComponent>(entity);
    transform.Position = {0.0f, 0.0f, 0.0f};
    transform.Dirty = true;

    auto& velocity = scene.GetRegistry().AddComponent<ge::VelocityComponent>(entity);
    velocity.Linear = {2.0f, 0.0f, 0.0f};
    velocity.AngularDegrees = {0.0f, 90.0f, 0.0f};

    scene.OnUpdate(0.5f);

    const auto& updated = scene.GetRegistry().GetComponent<ge::TransformComponent>(entity);
    EXPECT_NEAR(updated.Position.x, 1.0f, 1.0e-5f);
    EXPECT_NEAR(updated.Rotation.y, 45.0f, 1.0e-5f);
}

TEST(SceneTests, DestroyEntityClearsChildParentReference)
{
    ge::Scene scene;
    const ge::Entity parent = scene.CreateEntity("Parent");
    const ge::Entity child = scene.CreateEntity("Child");

    ASSERT_TRUE(scene.SetParent(child, parent));
    EXPECT_EQ(scene.GetRegistry().GetComponent<ge::TransformComponent>(child).Parent, parent);

    scene.DestroyEntity(parent);

    EXPECT_EQ(scene.GetRegistry().GetComponent<ge::TransformComponent>(child).Parent, ge::NullEntity);
}

TEST(SceneManagerTests, CreateSwitchAndRemove)
{
    ge::SceneManager manager;

    ge::Scene& first = manager.CreateScene("Level1");
    first.CreateEntity("E");
    EXPECT_EQ(manager.GetSceneCount(), 1u);
    EXPECT_EQ(manager.GetActiveSceneName(), "Level1");

    // 同名不会重复创建
    ge::Scene& again = manager.CreateScene("Level1");
    EXPECT_EQ(&first, &again);
    EXPECT_EQ(manager.GetSceneCount(), 1u);

    manager.CreateScene("Level2");
    EXPECT_TRUE(manager.SetActiveScene("Level2"));
    EXPECT_EQ(manager.GetActiveScene()->GetName(), "Level2");

    EXPECT_FALSE(manager.SetActiveScene("Missing"));
    EXPECT_TRUE(manager.RemoveScene("Level2"));
    EXPECT_EQ(manager.GetSceneCount(), 1u);
    EXPECT_EQ(manager.GetActiveScene()->GetName(), "Level1");
}
