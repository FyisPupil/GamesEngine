// =============================================================================
// Renderer 集成测试
//
// 关键点：Renderer 是「读 ECS 组件 + 通过 RHI 提交」的组件，所以这里用
// 真实场景 + 离屏 framebuffer + 像素回读来验证，而不是 mock。
// =============================================================================
#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

#include "GamesEngine/Core/Log.h"
#include "GamesEngine/Platform/Window.h"
#include "GamesEngine/RHI/BackendFactory.h"
#include "GamesEngine/RHI/RHIDevice.h"
#include "GamesEngine/Render/Geometry/CubeGeometry.h"
#include "GamesEngine/Renderer/RenderQueue.h"
#include "GamesEngine/Renderer/Renderer.h"
#include "GamesEngine/Scene/Components/CameraComponent.h"
#include "GamesEngine/Scene/Components/MaterialComponent.h"
#include "GamesEngine/Scene/Components/MeshComponent.h"
#include "GamesEngine/Scene/Components/TransformComponent.h"
#include "GamesEngine/Scene/Scene.h"
#include "OpenGLBackend.h"

namespace
{
    constexpr std::uint32_t kTargetSize = 64;
    constexpr const char* kQuadMeshName = "test://quad";

    struct Pixel
    {
        int R = 0;
        int G = 0;
        int B = 0;
        int A = 0;
    };

    // 2x2 的四边形，位于 XY 平面、法线 +Z，从 +Z 看是 CCW（与背面剔除一致）
    ge::MeshHandle CreateQuadMesh(ge::Renderer& renderer, const char* name = kQuadMeshName)
    {
        const ge::geometry::MeshVertex vertices[4] = {
            {{-1.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}},
            {{1.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f}},
            {{1.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f}},
            {{-1.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f}},
        };
        const std::uint32_t indices[6] = {0, 1, 2, 0, 2, 3};

        return renderer.CreateMeshFromGeometry(name, vertices, 4, indices, 6);
    }

    void AddCamera(ge::Scene& scene, const glm::vec3& position, const glm::vec3& target)
    {
        const ge::Entity camera = scene.CreateEntity("Camera");
        auto& transform = scene.GetRegistry().AddComponent<ge::TransformComponent>(camera);
        transform.Position = position;
        transform.Rotation = {0.0f, 0.0f, 0.0f};
        transform.Dirty = true;

        // 用 LookAt 求出朝向对应的欧拉角，交给 CameraSystem 从 Transform 推导视图矩阵
        const glm::vec3 forward = glm::normalize(target - position);
        transform.Rotation = {glm::degrees(std::asin(forward.y)),
                              -glm::degrees(std::atan2(forward.z, forward.x)) - 90.0f, 0.0f};

        scene.GetRegistry().AddComponent<ge::CameraComponent>(camera, 60.0f, 0.1f, 100.0f);
    }

    ge::Entity AddQuadEntity(ge::Scene& scene, const char* meshName = kQuadMeshName, const glm::vec4& albedo = {1.0f, 0.0f, 0.0f, 1.0f})
    {
        const ge::Entity entity = scene.CreateEntity("Quad");
        scene.GetRegistry().AddComponent<ge::TransformComponent>(entity);

        auto& mesh = scene.GetRegistry().AddComponent<ge::MeshComponent>(entity);
        mesh.SourcePath = meshName;

        auto& material = scene.GetRegistry().AddComponent<ge::MaterialComponent>(entity);
        material.Albedo = albedo;
        return entity;
    }

    class RendererTest : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            ge::Log::Init("Renderer-Tests");

            ge::WindowProps props;
            props.Title = "Renderer Test";
            props.Width = 64;
            props.Height = 64;
            props.Visible = false;
            props.VSync = false;

            m_Window = ge::Window::Create(props);
            ASSERT_NE(m_Window, nullptr);

            ge::rhi::RegisterOpenGLBackend();

            ge::rhi::DeviceDesc deviceDesc;
            deviceDesc.TargetWindow = m_Window.get();
            deviceDesc.VSync = false;

            m_Device = ge::rhi::CreateDevice(ge::rhi::GraphicsAPI::OpenGL, deviceDesc);
            if (!m_Device)
            {
                GTEST_SKIP() << "当前环境无法创建 OpenGL 设备";
            }

            m_Renderer = std::make_unique<ge::Renderer>(*m_Device);
            ASSERT_TRUE(m_Renderer->IsValid());

            ge::rhi::FramebufferDesc framebufferDesc;
            framebufferDesc.Width = kTargetSize;
            framebufferDesc.Height = kTargetSize;
            framebufferDesc.HasColor = true;
            framebufferDesc.HasDepth = true;
            m_Framebuffer = m_Device->CreateFramebuffer(framebufferDesc);
            ASSERT_NE(m_Framebuffer, nullptr);
            ASSERT_TRUE(m_Framebuffer->IsValid());

            m_Renderer->SetTarget(m_Framebuffer.get());
            m_Renderer->SetViewportSize(kTargetSize, kTargetSize);
            m_Renderer->SetClearColor({0.07f, 0.08f, 0.10f, 1.0f});
        }

        void TearDown() override
        {
            if (m_Renderer)
            {
                m_Renderer->ClearMeshes();
            }
            m_Renderer.reset();
            if (m_Device)
            {
                m_Device->WaitIdle();
            }
            m_Framebuffer.reset();
            m_Device.reset();
            m_Window.reset();
            ge::Log::Shutdown();
        }

        void RenderScene(ge::Scene& scene)
        {
            scene.OnUpdate(0.0f); // 计算世界矩阵与摄像机视图矩阵
            m_Device->BeginFrame();
            m_Renderer->Render(scene);
            m_Device->EndFrame();
        }

        Pixel ReadCenterPixel()
        {
            std::vector<std::uint8_t> pixels;
            if (!m_Device->ReadPixels(m_Framebuffer.get(), 0, 0, pixels))
            {
                ADD_FAILURE() << "ReadPixels 失败";
                return {};
            }

            const std::size_t index =
                (static_cast<std::size_t>(kTargetSize / 2) * kTargetSize + kTargetSize / 2) * 4u;
            return {pixels[index + 0], pixels[index + 1], pixels[index + 2], pixels[index + 3]};
        }

        std::unique_ptr<ge::Window> m_Window;
        std::unique_ptr<ge::rhi::RHIDevice> m_Device;
        std::unique_ptr<ge::Renderer> m_Renderer;
        std::unique_ptr<ge::rhi::RHIFramebuffer> m_Framebuffer;
    };
}

// -----------------------------------------------------------------------------
// 纯 CPU：渲染队列排序
// -----------------------------------------------------------------------------
TEST(RenderQueueTests, SortsOpaqueItemsFrontToBack)
{
    ge::RenderQueue queue;

    ge::RenderItem far;
    far.Mesh = 3;
    far.DistanceToCamera = 9.0f;

    ge::RenderItem nearItem;
    nearItem.Mesh = 1;
    nearItem.DistanceToCamera = 1.0f;

    ge::RenderItem middle;
    middle.Mesh = 2;
    middle.DistanceToCamera = 4.0f;

    queue.Submit(far);
    queue.Submit(nearItem);
    queue.Submit(middle);
    queue.SortOpaqueFrontToBack();

    ASSERT_EQ(queue.GetCount(), 3u);
    EXPECT_EQ(queue.GetItems()[0].Mesh, 1u);
    EXPECT_EQ(queue.GetItems()[1].Mesh, 2u);
    EXPECT_EQ(queue.GetItems()[2].Mesh, 3u);
}

// -----------------------------------------------------------------------------
// GPU：场景网格真的被画出来了
// -----------------------------------------------------------------------------
TEST_F(RendererTest, RendersSceneMeshesIntoOffscreenTarget)
{
    const ge::MeshHandle quad = CreateQuadMesh(*m_Renderer);
    ASSERT_NE(quad, ge::kInvalidMeshHandle);

    ge::Scene scene("RendererTest");
    scene.OnViewportResize(kTargetSize, kTargetSize);
    AddCamera(scene, {0.0f, 0.0f, 3.0f}, {0.0f, 0.0f, 0.0f});
    AddQuadEntity(scene, kQuadMeshName, {1.0f, 0.0f, 0.0f, 1.0f});

    RenderScene(scene);

    const Pixel center = ReadCenterPixel();
    EXPECT_GT(center.R, 140) << "中心像素应该被红色四边形覆盖";
    EXPECT_LT(center.G, 40);
    EXPECT_LT(center.B, 40);

    const ge::RendererStats& stats = m_Renderer->GetStats();
    EXPECT_EQ(stats.TotalEntities, 1u);
    EXPECT_EQ(stats.VisibleMeshes, 1u);
    EXPECT_EQ(stats.DrawCalls, 1u);
}

// -----------------------------------------------------------------------------
// 不可见实体不进入渲染队列，背景保持清屏色
// -----------------------------------------------------------------------------
TEST_F(RendererTest, InvisibleMeshIsSkipped)
{
    ASSERT_NE(CreateQuadMesh(*m_Renderer), ge::kInvalidMeshHandle);

    ge::Scene scene("Invisible");
    scene.OnViewportResize(kTargetSize, kTargetSize);
    AddCamera(scene, {0.0f, 0.0f, 3.0f}, {0.0f, 0.0f, 0.0f});

    const ge::Entity quad = AddQuadEntity(scene);
    scene.GetRegistry().GetComponent<ge::MeshComponent>(quad).Visible = false;

    RenderScene(scene);

    // 清屏色 0.07 / 0.08 / 0.10 → 18 / 20 / 26
    const Pixel center = ReadCenterPixel();
    EXPECT_NEAR(center.R, 18, 3);
    EXPECT_NEAR(center.G, 20, 3);
    EXPECT_NEAR(center.B, 26, 3);

    EXPECT_EQ(m_Renderer->GetStats().VisibleMeshes, 0u);
    EXPECT_EQ(m_Renderer->GetStats().DrawCalls, 0u);
    EXPECT_EQ(m_Renderer->GetStats().Skipped, 1u);
}

// -----------------------------------------------------------------------------
// 网格名找不到时跳过，不崩溃
// -----------------------------------------------------------------------------
TEST_F(RendererTest, UnknownMeshIsSkippedWithoutCrash)
{
    ge::Scene scene("MissingMesh");
    scene.OnViewportResize(kTargetSize, kTargetSize);
    AddCamera(scene, {0.0f, 0.0f, 3.0f}, {0.0f, 0.0f, 0.0f});
    AddQuadEntity(scene, "test://does-not-exist");

    RenderScene(scene);

    EXPECT_EQ(m_Renderer->GetStats().DrawCalls, 0u);
    EXPECT_EQ(m_Renderer->GetStats().Skipped, 1u);
}

// -----------------------------------------------------------------------------
// 多实体：DrawCall 数与可见数一致
// -----------------------------------------------------------------------------
TEST_F(RendererTest, MultipleEntitiesProduceMatchingDrawCalls)
{
    ASSERT_NE(CreateQuadMesh(*m_Renderer), ge::kInvalidMeshHandle);

    ge::Scene scene("Multi");
    scene.OnViewportResize(kTargetSize, kTargetSize);
    AddCamera(scene, {0.0f, 0.0f, 6.0f}, {0.0f, 0.0f, 0.0f});

    for (int i = 0; i < 3; ++i)
    {
        const ge::Entity entity = AddQuadEntity(scene, kQuadMeshName, {0.2f, 0.9f, 0.3f, 1.0f});
        auto& transform = scene.GetRegistry().GetComponent<ge::TransformComponent>(entity);
        transform.Position = {static_cast<float>(i) * 2.5f - 2.5f, 0.0f, 0.0f};
        transform.Dirty = true;
    }

    RenderScene(scene);

    const ge::RendererStats& stats = m_Renderer->GetStats();
    EXPECT_EQ(stats.TotalEntities, 3u);
    EXPECT_EQ(stats.VisibleMeshes, 3u);
    EXPECT_EQ(stats.DrawCalls, 3u);

    // 中间那个实体在视野中心，应该是绿色
    const Pixel center = ReadCenterPixel();
    EXPECT_LT(center.R, 120);
    EXPECT_GT(center.G, 120);
}

// -----------------------------------------------------------------------------
// 没有摄像机的场景不应该崩溃，也不提交绘制
// -----------------------------------------------------------------------------
TEST_F(RendererTest, SceneWithoutCameraSkipsRendering)
{
    ASSERT_NE(CreateQuadMesh(*m_Renderer), ge::kInvalidMeshHandle);

    ge::Scene scene("NoCamera");
    scene.OnViewportResize(kTargetSize, kTargetSize);
    AddQuadEntity(scene);

    RenderScene(scene);

    EXPECT_EQ(m_Renderer->GetStats().DrawCalls, 0u);
}
