#pragma once
// =============================================================================
// System：场景系统基类。约定：System 只依赖 Registry（数据）和自身状态，
// 不允许直接操作 GPU / 图形 API —— 渲染由阶段 07 的 Renderer 读取组件完成。
// =============================================================================
#include <string>

namespace ge
{
    class Registry;

    class System
    {
    public:
        virtual ~System() = default;

        virtual const char* GetName() const = 0;

        // 每帧调用；deltaTime 单位为秒
        virtual void OnUpdate(Registry& registry, float deltaTime) = 0;
    };
}
