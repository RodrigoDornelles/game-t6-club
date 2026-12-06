#include "t6club/game/gesture.hpp"

#include <algorithm>
#include <cmath>

namespace T6::game {

namespace {

constexpr float kMinAspect = 0.25f;
constexpr float kMaxAspect = 4.0f;

constexpr void point(PadState& pad, Dir dir) {
    pad.dpad_up = dir == Dir::Up;
    pad.dpad_down = dir == Dir::Down;
    pad.dpad_left = dir == Dir::Left;
    pad.dpad_right = dir == Dir::Right;
}

}

void Gesture::set_aspect(float aspect) { aspect_ = std::isfinite(aspect) ? std::clamp(aspect, kMinAspect, kMaxAspect) : 16.0f / 9.0f; }

void Gesture::reset() {
    phase_ = Phase::Idle;
    armed_ = false;
    pending_ = 0;
    script_taps_ = 0;
    dir_ = Dir::None;
}

void Gesture::begin_script() {
    script_taps_ = std::clamp(pending_, 1, kMostTaps);
    script_dir_ = dir_;
    script_clock_ = 0.0f;
    pending_ = 0;
    dir_ = Dir::None;
}

PadState Gesture::advance_script(float dt) {
    PadState out;
    if (script_taps_ == 0) return out;
    constexpr float kStep = kTapTime + kTapPause;
    if (script_clock_ >= kStep * static_cast<float>(script_taps_)) {
        script_taps_ = 0;
        return out;
    }
    out.action = std::fmod(script_clock_, kStep) < kTapTime;
    point(out, script_dir_);
    script_clock_ += dt;
    return out;
}

PadState Gesture::update(const base::Pointer& pointer, float dt) {
    const bool down = pointer.present && pointer.down && std::isfinite(pointer.x) && std::isfinite(pointer.y);
    if (!down) armed_ = true;
    const bool pressed = down && armed_ && phase_ != Phase::Holding && phase_ != Phase::Dragging && phase_ != Phase::Pressed;

    switch (phase_) {
        case Phase::Idle:
        case Phase::Waiting:
            if (phase_ == Phase::Waiting) {
                age_ += dt;
                if (age_ >= kFollowGap) {
                    begin_script();
                    phase_ = Phase::Idle;
                }
            }
            if (pressed) {
                x_ = pointer.x;
                y_ = pointer.y;
                age_ = 0.0f;
                phase_ = Phase::Pressed;
            }
            break;
        case Phase::Pressed: {
            age_ += dt;
            if (!down) {
                pending_ = std::min(pending_ + 1, kMostTaps);
                age_ = 0.0f;
                if (pending_ >= kMostTaps) {
                    begin_script();
                    phase_ = Phase::Idle;
                } else {
                    phase_ = Phase::Waiting;
                }
                break;
            }
            const float across = (pointer.x - x_) * std::max(aspect_, 1.0f);
            const float vertical = (pointer.y - y_) * std::max(1.0f / aspect_, 1.0f);
            if (std::max(std::fabs(across), std::fabs(vertical)) >= kDragDistance) {
                if (pending_ > 0) begin_script();
                dir_ = std::fabs(across) > std::fabs(vertical) ? (across < 0.0f ? Dir::Left : Dir::Right) : (vertical < 0.0f ? Dir::Up : Dir::Down);
                phase_ = Phase::Dragging;
            } else if (age_ >= kHoldAfter) {
                if (pending_ > 0) begin_script();
                phase_ = Phase::Holding;
            }
            break;
        }
        case Phase::Holding:
            if (!down) phase_ = Phase::Idle;
            break;
        case Phase::Dragging:
            if (!down) {
                pending_ = 1;
                age_ = 0.0f;
                phase_ = Phase::Waiting;
            }
            break;
    }

    PadState out = advance_script(dt);
    if (phase_ == Phase::Holding && script_taps_ == 0) out.action = true;
    return out;
}

}
