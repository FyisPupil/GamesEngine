#pragma once
// =============================================================================
// 键码：数值与 GLFW 的 GLFW_KEY_* 完全一致（GLFW 公钥值稳定），
// 这样 Engine 公共接口不需要暴露 GLFW 头文件，后端转换成本为零。
// 只列出当前用到的键，后续按需补充。
// =============================================================================
#include <cstdint>

namespace ge
{
    enum class Key : std::int32_t
    {
        Unknown = -1,
        Space = 32,
        Apostrophe = 39,
        Comma = 44,
        Minus = 45,
        Period = 46,
        Slash = 47,
        Num0 = 48, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
        Semicolon = 59,
        Equal = 61,
        A = 65, B, C, D, E, F, G, H, I, J, K, L, M,
        N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
        LeftBracket = 91,
        Backslash = 92,
        RightBracket = 93,
        GraveAccent = 96,
        Escape = 256,
        Enter = 257,
        Tab = 258,
        Backspace = 259,
        Insert = 260,
        Delete = 261,
        Right = 262,
        Left = 263,
        Down = 264,
        Up = 265,
        PageUp = 266,
        PageDown = 267,
        Home = 268,
        End = 269,
        CapsLock = 280,
        F1 = 290, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
        LeftShift = 340,
        LeftControl = 341,
        LeftAlt = 342,
        LeftSuper = 343,
        RightShift = 344,
        RightControl = 345,
        RightAlt = 346
    };

    enum class Mouse : std::int32_t
    {
        ButtonLeft = 0,
        ButtonRight = 1,
        ButtonMiddle = 2
    };
}
