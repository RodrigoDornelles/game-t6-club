#pragma once

#include <algorithm>
#include <cmath>

#include "t6club/base/math.hpp"

namespace T6::game {

// Critically damped spring, solved exactly so any frame time is stable: the value eases toward the target with no overshoot and its
// velocity is continuous, so whatever feeds it can jump without the motion showing a step. omega is the stiffness in 1/s (the value
// settles in about 4/omega seconds, and lags a steadily moving target by 2/omega).
template <typename T>
class Damped {
public:
    Damped() = default;
    explicit Damped(T value) : value_{value} {}

    const T& update(const T& target, float omega, float dt) {
        const float decay = std::exp(-omega * dt);
        const T offset = value_ - target;
        const T carry = velocity_ + offset * omega;
        value_ = target + (offset + carry * dt) * decay;
        velocity_ = (carry - (offset + carry * dt) * omega) * decay;
        return value_;
    }

    void snap(const T& value) {
        value_ = value;
        velocity_ = T{};
    }

    const T& value() const { return value_; }
    const T& velocity() const { return velocity_; }

private:
    T value_{};
    T velocity_{};
};

// The same for an orientation: the spring acts on the rotation vector that takes the target to the current pose.
class DampedTurn {
public:
    const base::Mat3& update(const base::Mat3& target, float omega, float dt) {
        const base::Mat3 gap = current_ * target.transposed();
        const base::Vec3 offset = rotation_vector(gap);
        const base::Vec3 carry = velocity_ + offset * omega;
        const float decay = std::exp(-omega * dt);
        const base::Vec3 next = (offset + carry * dt) * decay;
        velocity_ = (carry - (offset + carry * dt) * omega) * decay;
        current_ = rotation_from(next) * target;
        return current_;
    }

    void snap(const base::Mat3& pose) {
        current_ = pose;
        velocity_ = {};
    }

private:
    static base::Vec3 rotation_vector(const base::Mat3& m) {
        const auto at = [&](int r, int c) { return m.m[static_cast<std::size_t>(r * 3 + c)]; };
        const float cosine = base::clamp((at(0, 0) + at(1, 1) + at(2, 2) - 1.0f) * 0.5f, -1.0f, 1.0f);
        const base::Vec3 axis{at(2, 1) - at(1, 2), at(0, 2) - at(2, 0), at(1, 0) - at(0, 1)};
        const float sine = axis.length();
        if (sine < 1e-6f) return {};
        return axis * (std::atan2(sine * 0.5f, cosine) / sine);
    }

    static base::Mat3 rotation_from(const base::Vec3& vector) {
        const float angle = vector.length();
        if (angle < 1e-7f) return base::Mat3::identity();
        return base::Mat3::axis_angle(vector * (1.0f / angle), angle);
    }

    base::Mat3 current_ = base::Mat3::identity();
    base::Vec3 velocity_;
};

}
