#include <gtest/gtest.h>

#include <string>

#include "GamesEngine/Core/Event.h"
#include "GamesEngine/Core/KeyCodes.h"

TEST(EventTests, DispatchMatchingTypeInvokesHandler)
{
    ge::WindowResizeEvent event(800, 600);
    ge::EventDispatcher dispatcher(event);

    bool called = false;
    const bool matched = dispatcher.Dispatch<ge::WindowResizeEvent>([&](ge::WindowResizeEvent& e) {
        called = true;
        EXPECT_EQ(e.GetWidth(), 800u);
        EXPECT_EQ(e.GetHeight(), 600u);
        return true;
    });

    EXPECT_TRUE(matched);
    EXPECT_TRUE(called);
    EXPECT_TRUE(event.Handled);
}

TEST(EventTests, DispatchMismatchedTypeReturnsFalse)
{
    ge::WindowResizeEvent event(800, 600);
    ge::EventDispatcher dispatcher(event);

    const bool matched = dispatcher.Dispatch<ge::WindowCloseEvent>([](ge::WindowCloseEvent&) { return true; });

    EXPECT_FALSE(matched);
    EXPECT_FALSE(event.Handled);
}

TEST(EventTests, HandlerReturnValueDrivesHandledFlag)
{
    ge::KeyPressedEvent press(static_cast<int>(ge::Key::A), 0);
    ge::EventDispatcher dispatcher(press);

    dispatcher.Dispatch<ge::KeyPressedEvent>([](ge::KeyPressedEvent&) { return false; });
    EXPECT_FALSE(press.Handled);
}

TEST(EventTests, CategoryFlagsMatch)
{
    ge::KeyPressedEvent press(static_cast<int>(ge::Key::W), 0);
    EXPECT_TRUE(press.IsInCategory(ge::EventCategory::Input));
    EXPECT_TRUE(press.IsInCategory(ge::EventCategory::Keyboard));
    EXPECT_FALSE(press.IsInCategory(ge::EventCategory::Mouse));

    ge::MouseMovedEvent move(1.0f, 2.0f);
    EXPECT_TRUE(move.IsInCategory(ge::EventCategory::Mouse));
    EXPECT_FALSE(move.IsInCategory(ge::EventCategory::Keyboard));

    // Input | Keyboard | Mouse 这类组合也要能命中
    ge::MouseButtonPressedEvent button(0);
    EXPECT_TRUE(button.IsInCategory(ge::EventCategory::MouseButton));
    EXPECT_TRUE(button.IsInCategory(ge::EventCategory::Mouse));
    EXPECT_TRUE(button.IsInCategory(ge::EventCategory::Input));
}

TEST(EventTests, EventNamesAndToString)
{
    ge::WindowCloseEvent close;
    EXPECT_STREQ(close.GetName(), "WindowClose");

    ge::WindowResizeEvent resize(1024, 768);
    EXPECT_STREQ(resize.GetName(), "WindowResize");
    EXPECT_NE(resize.ToString().find("1024"), std::string::npos);
    EXPECT_NE(resize.ToString().find("768"), std::string::npos);
}
