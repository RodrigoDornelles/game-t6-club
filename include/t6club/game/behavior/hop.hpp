#pragma once

#include <algorithm>
#include <cmath>

#include "t6club/base/math.hpp"

namespace T6::game {

// A small two-footed hop as a closed-form pelvis height (metres over the standing pelvis). On the floor the pelvis follows a cubic from
// where it is to the take-off (legs straight, heels up: `kExtension` above standing, rising at the take-off speed), with a dip in the
// middle for the counter-movement; in the air it is ballistic; after the touchdown it sinks and comes back. A hop asked for while one is
// under way is kept and launched from the next touchdown, so a held button bounces at a steady rhythm instead of dropping presses.
class Hop {
public:
    struct Sample {
        float pelvis = 0.0f;
        float feet = 0.0f;
        float toes = 0.0f;
        bool airborne = false;
    };

    static constexpr float kGravity = base::kGravity;
    static constexpr float kExtension = 0.045f;
    static constexpr float kHeelShare = 0.025f;
    static constexpr float kPush = 0.16f;
    static constexpr float kPushDip = 0.030f;
    static constexpr float kContact = 0.15f;
    static constexpr float kLand = 0.22f;
    static constexpr float kLandDip = 0.030f;
    static constexpr float kTuck = 0.25f;

    void ask(float height) { pending_ = std::max(pending_, height); }
    bool busy() const { return phase_ != Phase::Still || pending_ > 0.0f; }
    // Seconds from now until the feet are back on the floor if a hop of `height` started now: for timing a split step.
    static float span(float height) { return kPush + 2.0f * std::sqrt(2.0f * kGravity * height) / kGravity; }

    Sample update(float dt) {
        t_ += dt;
        if (phase_ == Phase::Still && pending_ > 0.0f) launch(0.0f, 0.0f, kPush, kPushDip);
        if (phase_ == Phase::Flight && t_ >= air_) {
            const float landing = speed_;
            if (pending_ > 0.0f) {
                launch(kExtension, -landing, kContact, 0.0f);
            } else {
                segment_ = {kExtension, -landing, 0.0f, 0.0f, kLand, kLandDip};
                phase_ = Phase::Land;
                t_ = 0.0f;
            }
        }
        if ((phase_ == Phase::Push) && t_ >= segment_.time) {
            phase_ = Phase::Flight;
            t_ -= segment_.time;
        }
        if (phase_ == Phase::Land && pending_ > 0.0f) launch(segment_.at(t_), segment_.slope(t_), kPush, kPushDip * 0.5f);
        if (phase_ == Phase::Land && t_ >= segment_.time) phase_ = Phase::Still;

        Sample out;
        if (phase_ == Phase::Flight) {
            const float rise = speed_ * t_ - 0.5f * kGravity * t_ * t_;
            out.pelvis = kExtension + rise;
            out.feet = rise * (1.0f + kTuck * std::sin(base::kPi * std::clamp(t_ / air_, 0.0f, 1.0f)));
            out.toes = 1.0f;
            out.airborne = true;
        } else if (phase_ != Phase::Still) {
            out.pelvis = segment_.at(t_);
            out.toes = std::clamp((out.pelvis - (kExtension - kHeelShare)) / kHeelShare, 0.0f, 1.0f);
        }
        return out;
    }

private:
    enum class Phase { Still, Push, Flight, Land };

    // Hermite cubic from (y0, v0) to (y1, v1) over `time`, minus a bump that is flat at both ends.
    struct Segment {
        float y0 = 0.0f, v0 = 0.0f, y1 = 0.0f, v1 = 0.0f, time = 1.0f, dip = 0.0f;
        float at(float t) const {
            const float s = std::clamp(t / time, 0.0f, 1.0f);
            const float s2 = s * s, s3 = s2 * s, u = s * (1.0f - s);
            return (2.0f * s3 - 3.0f * s2 + 1.0f) * y0 + (s3 - 2.0f * s2 + s) * time * v0 + (3.0f * s2 - 2.0f * s3) * y1 + (s3 - s2) * time * v1 - 16.0f * dip * u * u;
        }
        float slope(float t) const {
            const float s = std::clamp(t / time, 0.0f, 1.0f);
            const float s2 = s * s, u = s * (1.0f - s);
            return ((6.0f * s2 - 6.0f * s) * (y0 - y1) + (3.0f * s2 - 4.0f * s + 1.0f) * time * v0 + (3.0f * s2 - 2.0f * s) * time * v1 - 32.0f * dip * u * (1.0f - 2.0f * s)) / time;
        }
    };

    void launch(float y, float v, float time, float dip) {
        speed_ = std::sqrt(2.0f * kGravity * pending_);
        air_ = 2.0f * speed_ / kGravity;
        segment_ = {y, v, kExtension, speed_, time, dip};
        pending_ = 0.0f;
        phase_ = Phase::Push;
        t_ = 0.0f;
    }

    Phase phase_ = Phase::Still;
    Segment segment_;
    float t_ = 0.0f;
    float speed_ = 0.0f;
    float air_ = 0.0f;
    float pending_ = 0.0f;
};

}
