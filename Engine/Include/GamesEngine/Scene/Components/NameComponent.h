#pragma once
// =============================================================================
// NameComponent：实体名字（层次面板、序列化、日志都要用）
// =============================================================================
#include <string>

namespace ge
{
    struct NameComponent
    {
        std::string Name = "Entity";
    };
}
