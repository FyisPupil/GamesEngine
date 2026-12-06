#include <GraphicEngine.h>
#include <flecs.h>
#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <string>
#include <vector>
#include <cstring>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

// =============================
// Component
// =============================


// 位置组件
struct Position
{
    float x;
    float y;
};


// 速度组件
struct Velocity
{
    float x;
    float y;
};


// 血量组件
struct Health
{
    int value;
};


static void runEcsDemo()
{
    // 创建 ECS World

    flecs::world world;
    VkInstanceCreateInfo instInfo{};
    instInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    uint32_t extCount = 0;


    // =============================
    // 注册Component
    // =============================

    world.component<Position>();

    world.component<Velocity>();

    world.component<Health>();
    


    // =============================
    // 注册System
    // =============================


    world.system<Position, Velocity>()
        .each(
            [](Position& p, Velocity& v)
            {

                p.x += v.x;

                p.y += v.y;

            }
        );



    world.system<Health>()
        .each(
            [](Health& hp)
            {
                hp.value--;
            }
        );




    // =============================
    // 创建Entity
    // =============================



    auto player =
        world.entity("Player");



    player.set<Position>(
    {
        0,
        0
    });



    player.set<Velocity>(
    {
        1,
        0.5
    });



    player.set<Health>(
    {
        100
    });




    auto enemy =
        world.entity("Enemy");



    enemy.set<Position>(
    {
        10,
        5
    });



    enemy.set<Velocity>(
    {
        -0.5,
        0
    });



    enemy.set<Health>(
    {
        50
    });




    // =============================
    // ECS Game Loop
    // =============================


    for(int frame=0; frame<10; frame++)
    {


        std::cout
            << "\n====== Frame "
            << frame
            << " ======"
            << std::endl;



        // 执行所有System

        world.progress();




        // 获取Player数据


        const Position& p =
            player.get<Position>();


        const Health& hp =
            player.get<Health>();




        std::cout
            << "Player Position : "
            << p.x
            << ", "
            << p.y
            << std::endl;



        std::cout
            << "Player HP : "
            << hp.value
            << std::endl;

    }
    auto e = world.entity();
    if(e.is_alive())
    {
        std::cout << "Entity is alive" << std::endl;
    }
    else
    {
        std::cout << "Entity is not alive" << std::endl;
    }
    e.destruct();
    if(e.is_alive())
    {
        std::cout << "Entity is alive" << std::endl;
    }
    else
    {
        std::cout << "Entity is not alive" << std::endl;
    }
}

// =============================
// Entry point
// =============================
//
//   (no arguments)          windowed sprite showcase, Esc quits
//   --selftest <file.png>   hidden window, one frame at --time, written to <file.png>
//   --time <seconds>        animation time used by the self-test (default 2.7)
//   --ecs                   also run the flecs demo first

int main(int argc, char** argv)
{
    std::string selftestPath;
    float selftestTime = 2.7f;
    bool runEcs = false;

    for (int index = 1; index < argc; ++index)
    {
        const std::string argument = argv[index];
        if (argument == "--selftest" && index + 1 < argc)
        {
            selftestPath = argv[++index];
        }
        else if (argument == "--time" && index + 1 < argc)
        {
            selftestTime = std::stof(argv[++index]);
        }
        else if (argument == "--ecs")
        {
            runEcs = true;
        }
        else
        {
            std::cout << "[main] unknown argument: " << argument << '\n';
        }
    }

    if (runEcs)
    {
        runEcsDemo();
    }

    if (!selftestPath.empty())
    {
        fy::GraphicEngine engine(1280.0f, 800.0f, "Graphic Engine", GEtrue);
        engine.setElapsedSeconds(selftestTime);
        const bool written = engine.saveFrame(selftestPath);
        return written ? 0 : 1;
    }
    fy::GraphicEngine engine(1280.0f, 800.0f, "Graphic Engine");
    engine.run();

    return 0;
}
