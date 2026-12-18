#pragma once

#include <cmath>

namespace engine {

    struct Vec2 {
        float x = 0.0f;
        float y = 0.0f;
    };

    inline Vec2 operator+(Vec2 a, Vec2 b) { return { a.x + b.x, a.y + b.y }; }
    inline Vec2 operator-(Vec2 a, Vec2 b) { return { a.x - b.x, a.y - b.y }; }
    inline Vec2 operator*(Vec2 v, float s) { return { v.x * s, v.y * s }; }
    inline Vec2 operator*(float s, Vec2 v) { return v * s; }

    struct Vec3 {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    inline Vec3 operator+(Vec3 a, Vec3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
    inline Vec3 operator-(Vec3 a, Vec3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
    inline Vec3 operator-(Vec3 v) { return { -v.x, -v.y, -v.z }; }

    inline Vec3 operator*(Vec3 v, float s) { return { v.x * s, v.y * s, v.z * s }; }
    inline Vec3 operator*(float s, Vec3 v) { return v * s; }
    inline Vec3 operator/(Vec3 v, float s) { return v * (1.0f / s); }

    inline Vec3& operator+=(Vec3& a, Vec3 b) { a = a + b; return a; }
    inline Vec3& operator-=(Vec3& a, Vec3 b) { a = a - b; return a; }
    inline Vec3& operator*=(Vec3& v, float s) { v = v * s; return v; }

    inline float dot(Vec3 a, Vec3 b) {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    inline Vec3 cross(Vec3 a, Vec3 b) {
        return {
            a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x
        };
    }

    inline float lengthSquared(Vec3 v) { return dot(v, v); }
    inline float length(Vec3 v) { return std::sqrt(lengthSquared(v)); }

    inline Vec3 normalized(Vec3 v) {
        const float len = length(v);
        if (len == 0.0f) {
            return Vec3{};
        }
        return v / len;
    }

    struct Vec4 {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 0.0f;
    };

    inline Vec4 toVec4(Vec3 v, float w) { return { v.x, v.y, v.z, w }; }
    inline Vec3 toVec3(Vec4 v) { return { v.x, v.y, v.z }; }

    inline Vec3 perspectiveDivide(Vec4 v) {
        const float inv = 1.0f / v.w;
        return { v.x * inv, v.y * inv, v.z * inv };
    }

    constexpr float kPi = 3.14159265358979323846f;

    inline float radians(float degrees) {
        return degrees * (kPi / 180.0f);
    }

} // namespace engine