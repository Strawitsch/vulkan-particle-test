#pragma once

// =====================================================================
// Простейшая линейная алгебра для 3D-сцены (матрицы column-major, как Vulkan/GLM).
// Используется паттернами FLYWEIGHT (общие данные) и COMPOSITE (иерархия сцены).
// =====================================================================

#include <cmath>
#include <cstring>

namespace math {

struct Vec2 { float x=0, y=0; };
struct Vec3 {
    float x=0, y=0, z=0;
    Vec3() = default;
    Vec3(float a, float b, float c): x(a), y(b), z(c) {}
    Vec3 operator+(const Vec3& o) const { return {x+o.x, y+o.y, z+o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x-o.x, y-o.y, z-o.z}; }
    Vec3 operator*(float s) const { return {x*s, y*s, z*s}; }
    float length() const { return std::sqrt(x*x + y*y + z*z); }
};

struct Mat4 {
    float m[16];

    static Mat4 identity() {
        Mat4 r{};
        r.m[0]=r.m[5]=r.m[10]=r.m[15]=1.0f;
        return r;
    }

    static Mat4 translate(float tx, float ty, float tz) {
        Mat4 r = identity();
        r.m[12]=tx; r.m[13]=ty; r.m[14]=tz;
        return r;
    }

    static Mat4 scale(float sx, float sy, float sz) {
        Mat4 r{};
        r.m[0]=sx; r.m[5]=sy; r.m[10]=sz; r.m[15]=1.0f;
        return r;
    }

    static Mat4 rotateY(float angleRad) {
        Mat4 r = identity();
        float c = std::cos(angleRad), s = std::sin(angleRad);
        r.m[0]=c;  r.m[2]=-s;
        r.m[8]=s;  r.m[10]=c;
        return r;
    }

    static Mat4 perspective(float fovYRad, float aspect, float znear, float zfar) {
        Mat4 r{};
        float f = 1.0f / std::tan(fovYRad * 0.5f);
        r.m[0] = f / aspect;
        r.m[5] = f;
        r.m[10] = (zfar + znear) / (znear - zfar);
        r.m[11] = -1.0f;
        r.m[14] = (2.0f * zfar * znear) / (znear - zfar);
        return r;
    }

    static Mat4 lookAt(Vec3 eye, Vec3 center, Vec3 up) {
        Vec3 f = (center - eye);
        float fl = f.length(); if (fl > 0) f = f * (1.0f/fl);
        Vec3 s = cross(f, up);
        float sl = s.length(); if (sl > 0) s = s * (1.0f/sl);
        Vec3 u = cross(s, f);
        Mat4 r = identity();
        r.m[0]=s.x; r.m[4]=s.y; r.m[8]=s.z;
        r.m[1]=u.x; r.m[5]=u.y; r.m[9]=u.z;
        r.m[2]=-f.x; r.m[6]=-f.y; r.m[10]=-f.z;
        r.m[12]=-dot(s,eye); r.m[13]=-dot(u,eye); r.m[14]=dot(f,eye);
        return r;
    }

    Mat4 operator*(const Mat4& o) const {
        Mat4 r{};
        for (int col = 0; col < 4; ++col)
            for (int row = 0; row < 4; ++row) {
                float sum = 0;
                for (int k = 0; k < 4; ++k)
                    sum += m[k*4 + row] * o.m[col*4 + k];
                r.m[col*4 + row] = sum;
            }
        return r;
    }

    static Vec3 cross(Vec3 a, Vec3 b) {
        return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x};
    }
    static float dot(Vec3 a, Vec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
};

} // namespace math
