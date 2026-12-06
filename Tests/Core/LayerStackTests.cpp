#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "GamesEngine/Core/LayerStack.h"

namespace
{
    // 记录挂载/卸载/更新顺序的测试层
    class RecordingLayer final : public ge::Layer
    {
    public:
        RecordingLayer(std::string name, std::vector<std::string>& log) : Layer(std::move(name)), m_Log(log) {}

        void OnAttach() override { m_Log.push_back(GetName() + ":attach"); }
        void OnDetach() override { m_Log.push_back(GetName() + ":detach"); }
        void OnUpdate(float /*deltaTime*/) override { m_Log.push_back(GetName() + ":update"); }

    private:
        std::vector<std::string>& m_Log;
    };
}

TEST(LayerStackTests, LayersUpdateBeforeOverlays)
{
    std::vector<std::string> log;
    ge::LayerStack stack;

    stack.PushLayer(new RecordingLayer("A", log));
    stack.PushLayer(new RecordingLayer("B", log));
    stack.PushOverlay(new RecordingLayer("Overlay", log));

    log.clear(); // 丢掉 attach 记录，只看更新顺序
    for (ge::Layer* layer : stack)
    {
        layer->OnUpdate(0.016f);
    }

    ASSERT_EQ(log.size(), 3u);
    EXPECT_EQ(log[0], "A:update");
    EXPECT_EQ(log[1], "B:update");
    EXPECT_EQ(log[2], "Overlay:update");
}

TEST(LayerStackTests, AttachIsCalledOnPush)
{
    std::vector<std::string> log;
    ge::LayerStack stack;

    stack.PushLayer(new RecordingLayer("A", log));
    EXPECT_EQ(log.size(), 1u);
    EXPECT_EQ(log[0], "A:attach");
}

TEST(LayerStackTests, PopDetachesAndRemoves)
{
    std::vector<std::string> log;
    ge::LayerStack stack;

    auto* layerA = new RecordingLayer("A", log);
    stack.PushLayer(layerA);
    stack.PushLayer(new RecordingLayer("B", log));

    stack.PopLayer(layerA);

    EXPECT_EQ(log.back(), "A:detach");

    // 剩下 B：更新时只应看到 B
    log.clear();
    for (ge::Layer* layer : stack)
    {
        layer->OnUpdate(0.016f);
    }
    ASSERT_EQ(log.size(), 1u);
    EXPECT_EQ(log[0], "B:update");
}

TEST(LayerStackTests, DestructorDetachesRemainingLayers)
{
    std::vector<std::string> log;
    {
        ge::LayerStack stack;
        stack.PushLayer(new RecordingLayer("A", log));
        stack.PushOverlay(new RecordingLayer("B", log));
        EXPECT_EQ(log.size(), 2u); // 两个 attach
    }

    // 析构后两个层都应 detach
    EXPECT_EQ(log.size(), 4u);
    EXPECT_EQ(log[2], "A:detach");
    EXPECT_EQ(log[3], "B:detach");
}

TEST(LayerStackTests, OverlayPushedAfterLayerStaysLast)
{
    std::vector<std::string> log;
    ge::LayerStack stack;

    stack.PushOverlay(new RecordingLayer("Overlay", log));
    stack.PushLayer(new RecordingLayer("Layer", log));

    log.clear();
    for (ge::Layer* layer : stack)
    {
        layer->OnUpdate(0.016f);
    }

    ASSERT_EQ(log.size(), 2u);
    EXPECT_EQ(log[0], "Layer:update");
    EXPECT_EQ(log[1], "Overlay:update");
}
