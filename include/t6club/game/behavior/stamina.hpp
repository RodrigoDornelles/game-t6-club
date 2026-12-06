#pragma once

#include <algorithm>
#include <cmath>

#include "t6club/base/math.hpp"

namespace T6::game {

// Effort piles up with strokes and running and drains slowly in play, quickly once the point is over.
// It drives how fast and how deep the player breathes, which is what makes a hard point visible afterwards.
class Stamina {
public:
    void exert(float amount) { fatigue_ = std::min(1.0f, fatigue_ + amount); }

    void update(float dt, bool resting) {
        fatigue_ = std::max(0.0f, fatigue_ - (resting ? 0.13f : 0.010f) * dt);
        phase_ += (0.26f + 1.05f * fatigue_) * dt;
        phase_ -= std::floor(phase_);
    }

    float fatigue() const { return fatigue_; }
    float wave() const { return std::sin(2.0f * base::kPi * phase_); }

    // Chest pitch and shoulder heave, in radians.
    float chest() const { return wave() * (0.010f + 0.050f * fatigue_); }
    float shrug() const { return wave() * (0.008f + 0.075f * fatigue_); }

private:
    float fatigue_ = 0.0f;
    float phase_ = 0.0f;
};

}
