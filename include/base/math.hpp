#pragma once

#include <array>
#include <cmath>
#include <numbers>

namespace pingping::base {

struct Vec3 {
    float x{};
    float y{};
    float z{};

    constexpr Vec3 operator+(Vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(Vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator*(Vec3 o) const { return {x * o.x, y * o.y, z * o.z}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }

    constexpr float dot(Vec3 o) const { return x * o.x + y * o.y + z * o.z; }
    constexpr Vec3 cross(Vec3 o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
    float length() const { return std::sqrt(dot(*this)); }
    Vec3 normalized() const { return *this * (1.0f / length()); }
};

constexpr Vec3 operator*(float s, Vec3 v) { return v * s; }

constexpr float clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

inline constexpr float kPi = std::numbers::pi_v<float>;
inline constexpr float kGravity = 9.81f;

// Row-major rotation or basis: element (row, col) lives at m[row * 3 + col].
struct Mat3 {
    std::array<float, 9> m{1, 0, 0, 0, 1, 0, 0, 0, 1};

    static constexpr Mat3 identity() { return {}; }

    static Mat3 columns(Vec3 a, Vec3 b, Vec3 c) {
        Mat3 r;
        r.m = {a.x, b.x, c.x, a.y, b.y, c.y, a.z, b.z, c.z};
        return r;
    }

    static Mat3 axis_angle(Vec3 axis, float radians) {
        const float c = std::cos(radians);
        const float s = std::sin(radians);
        const float t = 1.0f - c;
        const Vec3 k = axis;
        Mat3 r;
        r.m = {t * k.x * k.x + c,       t * k.x * k.y - s * k.z, t * k.x * k.z + s * k.y,
               t * k.x * k.y + s * k.z, t * k.y * k.y + c,       t * k.y * k.z - s * k.x,
               t * k.x * k.z - s * k.y, t * k.y * k.z + s * k.x, t * k.z * k.z + c};
        return r;
    }

    static Mat3 rotation_x(float radians) { return axis_angle({1, 0, 0}, radians); }
    static Mat3 rotation_y(float radians) { return axis_angle({0, 1, 0}, radians); }
    static Mat3 rotation_z(float radians) { return axis_angle({0, 0, 1}, radians); }

    // Shortest rotation taking unit vector from onto unit vector to.
    static Mat3 between(Vec3 from, Vec3 to) {
        const Vec3 axis = from.cross(to);
        const float sine = axis.length();
        const float cosine = from.dot(to);
        if (sine > 1e-6f) return axis_angle(axis * (1.0f / sine), std::atan2(sine, cosine));
        if (cosine > 0.0f) return identity();
        const Vec3 side = std::fabs(from.x) < 0.9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
        return axis_angle(from.cross(side).normalized(), kPi);
    }

    Vec3 operator*(Vec3 v) const {
        return {m[0] * v.x + m[1] * v.y + m[2] * v.z, m[3] * v.x + m[4] * v.y + m[5] * v.z, m[6] * v.x + m[7] * v.y + m[8] * v.z};
    }

    Mat3 operator*(const Mat3& o) const {
        Mat3 r;
        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col) {
                r.m[row * 3 + col] = m[row * 3] * o.m[col] + m[row * 3 + 1] * o.m[3 + col] + m[row * 3 + 2] * o.m[6 + col];
            }
        }
        return r;
    }

    Mat3 transposed() const { return {{m[0], m[3], m[6], m[1], m[4], m[7], m[2], m[5], m[8]}}; }
};

// Column-major, as OpenGL expects: element (row, col) lives at m[col * 4 + row].
struct Mat4 {
    std::array<float, 16> m{};

    static constexpr Mat4 identity() {
        Mat4 r;
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
        return r;
    }

    static constexpr Mat4 translation(Vec3 t) {
        Mat4 r = identity();
        r.m[12] = t.x;
        r.m[13] = t.y;
        r.m[14] = t.z;
        return r;
    }

    static Mat4 from(const Mat3& rotation, Vec3 position) {
        Mat4 r = identity();
        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col) r.m[col * 4 + row] = rotation.m[row * 3 + col];
        }
        r.m[12] = position.x;
        r.m[13] = position.y;
        r.m[14] = position.z;
        return r;
    }

    static constexpr Mat4 scaling(float s) {
        Mat4 r = identity();
        r.m[0] = r.m[5] = r.m[10] = s;
        return r;
    }

    static Mat4 rotation_y(float radians) {
        const float c = std::cos(radians);
        const float s = std::sin(radians);
        Mat4 r = identity();
        r.m[0] = c;
        r.m[2] = -s;
        r.m[8] = s;
        r.m[10] = c;
        return r;
    }

    static Mat4 perspective(float fov_y, float aspect, float near_plane, float far_plane) {
        const float f = 1.0f / std::tan(fov_y * 0.5f);
        Mat4 r;
        r.m[0] = f / aspect;
        r.m[5] = f;
        r.m[10] = (far_plane + near_plane) / (near_plane - far_plane);
        r.m[11] = -1.0f;
        r.m[14] = 2.0f * far_plane * near_plane / (near_plane - far_plane);
        return r;
    }

    static Mat4 look_at(Vec3 eye, Vec3 target, Vec3 up) {
        const Vec3 f = (target - eye).normalized();
        const Vec3 s = f.cross(up).normalized();
        const Vec3 u = s.cross(f);
        Mat4 r = identity();
        r.m[0] = s.x;  r.m[4] = s.y;  r.m[8] = s.z;
        r.m[1] = u.x;  r.m[5] = u.y;  r.m[9] = u.z;
        r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
        r.m[12] = -s.dot(eye);
        r.m[13] = -u.dot(eye);
        r.m[14] = f.dot(eye);
        return r;
    }

    friend constexpr Mat4 operator*(const Mat4& a, const Mat4& b) {
        Mat4 r;
        for (int col = 0; col < 4; ++col) {
            for (int row = 0; row < 4; ++row) {
                float sum = 0.0f;
                for (int k = 0; k < 4; ++k) sum += a.m[k * 4 + row] * b.m[col * 4 + k];
                r.m[col * 4 + row] = sum;
            }
        }
        return r;
    }
};

}
