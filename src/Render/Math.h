#pragma once

// Minimal, header-only math used by the sprite renderer.
// Mat4 is column-major, exactly like the GLSL layout expected by glUniformMatrix4fv.

#include <cmath>

namespace fy::math
{
    struct Vec2
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    struct Vec3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    struct Vec4
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 0.0f;
    };

    inline Vec3 add(const Vec3& a, const Vec3& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
    inline Vec3 sub(const Vec3& a, const Vec3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
    inline Vec3 scale(const Vec3& v, float s) { return { v.x * s, v.y * s, v.z * s }; }
    inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

    inline Vec3 cross(const Vec3& a, const Vec3& b)
    {
        return {
            a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x
        };
    }

    inline Vec3 normalize(const Vec3& v)
    {
        const float lengthSquared = dot(v, v);
        if (lengthSquared <= 0.0f)
        {
            return { 0.0f, 0.0f, 0.0f };
        }
        const float invLength = 1.0f / std::sqrt(lengthSquared);
        return { v.x * invLength, v.y * invLength, v.z * invLength };
    }

    struct Mat4
    {
        // Column-major: m[column * 4 + row].
        float m[16] = {
            1.0f, 0.0f, 0.0f, 0.0f,
            0.0f, 1.0f, 0.0f, 0.0f,
            0.0f, 0.0f, 1.0f, 0.0f,
            0.0f, 0.0f, 0.0f, 1.0f
        };

        float& at(int column, int row) { return m[column * 4 + row]; }
        float at(int column, int row) const { return m[column * 4 + row]; }
    };

    inline Mat4 identity() { return Mat4{}; }

    // Right-handed, OpenGL clip space (-1..1 in z).
    inline Mat4 perspective(float fovYRadians, float aspect, float zNear, float zFar)
    {
        Mat4 result{};
        const float f = 1.0f / std::tan(fovYRadians * 0.5f);
        result.m[0] = f / (aspect > 0.0f ? aspect : 1.0f);
        result.m[5] = f;
        result.m[10] = (zFar + zNear) / (zNear - zFar);
        result.m[11] = -1.0f;
        result.m[14] = (2.0f * zFar * zNear) / (zNear - zFar);
        result.m[15] = 0.0f;
        return result;
    }

    inline Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up)
    {
        const Vec3 forward = normalize(sub(target, eye));
        const Vec3 side = normalize(cross(forward, up));
        const Vec3 cameraUp = cross(side, forward);

        Mat4 result{};
        result.m[0] = side.x;
        result.m[4] = side.y;
        result.m[8] = side.z;
        result.m[12] = -dot(side, eye);

        result.m[1] = cameraUp.x;
        result.m[5] = cameraUp.y;
        result.m[9] = cameraUp.z;
        result.m[13] = -dot(cameraUp, eye);

        result.m[2] = -forward.x;
        result.m[6] = -forward.y;
        result.m[10] = -forward.z;
        result.m[14] = dot(forward, eye);

        result.m[3] = 0.0f;
        result.m[7] = 0.0f;
        result.m[11] = 0.0f;
        result.m[15] = 1.0f;
        return result;
    }

    inline Mat4 multiply(const Mat4& a, const Mat4& b)
    {
        Mat4 result{};
        for (int column = 0; column < 4; ++column)
        {
            for (int row = 0; row < 4; ++row)
            {
                float sum = 0.0f;
                for (int k = 0; k < 4; ++k)
                {
                    sum += a.at(k, row) * b.at(column, k);
                }
                result.at(column, row) = sum;
            }
        }
        return result;
    }
}
