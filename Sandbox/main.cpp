// =============================================================================
// Sandbox：GamesEngine 的示例程序入口。
// 阶段 01/02 的验收目标：窗口能开、主循环能跑、事件能收、ESC 能优雅退出。
// =============================================================================
#include "SandboxLayer.h"

#include "GamesEngine/Core/Application.h"
#include "GamesEngine/Core/Log.h"

int main()
{
    ge::WindowProps props;
    props.Title = "GamesEngine Sandbox";
    props.Width = 1280;
    props.Height = 720;
    props.VSync = true;

    ge::Application app(props);
    app.PushLayer(new sandbox::SandboxLayer());
    app.Run();

    return 0;
}
