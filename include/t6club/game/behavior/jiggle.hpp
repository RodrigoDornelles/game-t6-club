#pragma once

#include <algorithm>
#include <cmath>

#include "t6club/base/math.hpp"

namespace T6::game {

struct SpringParams {
    float frequency = 4.0f;
    float damping = 0.2f;
    float limit = 0.02f;
    float gain = 0.5f;
    // How quickly what is shown follows the spring; lower leaves a longer, softer tail when the motion stops.
    float follow = 10.0f;
    base::Vec3 axes{1.0f, 1.0f, 1.0f};
    // Real tissue is much softer above its resting height than below it (measured ~9x); this is the stiffness ratio going up.
    float up_stiffness = 1.0f;
    // Natural frequency per axis relative to `frequency` (tissue rings faster up and down than sideways), and where it hangs at rest.
    base::Vec3 tune{1.0f, 1.0f, 1.0f};
    base::Vec3 rest;
};

// A point of soft tissue hanging off a body that moves: it lags behind the body's acceleration and rings back.
// Everything is in the body's own frame and in meters, so the same code can drive a bust, a cheek, or a tuft of hair.
class SpringPoint {
public:
    // `acceleration` is the anchor's, in the same frame as the offset; the tissue feels the opposite.
    void update(base::Vec3 acceleration, const SpringParams& params, float dt) {
        const float base_omega = 2.0f * base::kPi * params.frequency;
        const base::Vec3 omega{base_omega * params.tune.x, base_omega * params.tune.y, base_omega * params.tune.z};
        const base::Vec3 push = acceleration * -params.gain;
        const float top = std::max({omega.x, omega.y, omega.z});
        const int steps = std::max(1, static_cast<int>(std::ceil(dt * top * 0.25f)));
        const float h = dt / static_cast<float>(steps);

        for (int i = 0; i < steps; ++i) {
            const base::Vec3 away = offset_ - params.rest;
            const float up = offset_.y > params.rest.y ? params.up_stiffness : 1.0f;
            const base::Vec3 force{push.x - away.x * omega.x * omega.x - velocity_.x * 2.0f * params.damping * omega.x,
                                   push.y - away.y * omega.y * omega.y * up - velocity_.y * 2.0f * params.damping * omega.y,
                                   push.z - away.z * omega.z * omega.z - velocity_.z * 2.0f * params.damping * omega.z};
            velocity_ = velocity_ + force * h;
            offset_ = offset_ + velocity_ * h;
        }

        offset_ = offset_ * params.axes;
        const float length = offset_.length();
        if (length > params.limit * 3.0f) offset_ = offset_ * (params.limit * 3.0f / length);

        // Big swings flatten out smoothly instead of hitting a wall, and the result is eased so it never stops dead.
        const float soft = length > 1e-6f ? params.limit * std::tanh(length / params.limit) / length : 0.0f;
        shown_ = shown_ + (offset_ * soft - shown_) * (1.0f - std::exp(-params.follow * dt));
    }

    base::Vec3 offset() const { return shown_; }

private:
    base::Vec3 offset_;
    base::Vec3 velocity_;
    base::Vec3 shown_;
};

}
