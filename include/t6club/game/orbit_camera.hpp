#pragma once

#include <cmath>

#include "t6club/base/math.hpp"

namespace T6::game {

class OrbitCamera {
public:
    void steer(float orbit, float tilt, float zoom, float dt) {
        yaw_ += orbit * kTurnRate * dt;
        pitch_ = base::clamp(pitch_ + tilt * kTurnRate * dt, kMinPitch, kMaxPitch);
        distance_ = base::clamp(distance_ + zoom * kZoomRate * dt, min_distance_, max_distance_);
    }

    void frame(const base::Vec3& focus, float yaw, float pitch, float distance) {
        focus_ = focus;
        yaw_ = yaw;
        pitch_ = pitch;
        distance_ = distance;
    }

    void aim(const base::Vec3& focus) { focus_ = focus; }

    const base::Vec3& focus() const { return focus_; }
    float yaw() const { return yaw_; }
    float pitch() const { return pitch_; }
    float distance() const { return distance_; }

    void allow_distance(float nearest, float farthest) {
        min_distance_ = nearest;
        max_distance_ = farthest;
    }

    base::Vec3 eye() const {
        const float flat = std::cos(pitch_);
        return focus_ + base::Vec3{std::sin(yaw_) * flat, std::sin(pitch_), std::cos(yaw_) * flat} * distance_;
    }

    base::Mat4 view() const { return base::Mat4::look_at(eye(), focus_, {0.0f, 1.0f, 0.0f}); }

private:
    static constexpr float kTurnRate = 1.6f;
    static constexpr float kZoomRate = 4.0f;
    static constexpr float kMinPitch = 0.05f;
    static constexpr float kMaxPitch = 1.35f;

    base::Vec3 focus_{0.0f, 0.95f, 0.0f};
    float yaw_ = 0.55f;
    float pitch_ = 0.34f;
    float distance_ = 7.6f;
    float min_distance_ = 2.0f;
    float max_distance_ = 9.0f;
};

}
