#include "t6club/game/behavior/controller.hpp"

#include <algorithm>

#include "t6club/game/rally.hpp"

namespace T6::game {

namespace {

constexpr float kRecentDirection = 0.15f;
constexpr float kLeanRate = 2.5f;
constexpr float kSlack = 1.0f / 60.0f;

float approach(float value, float target, float rate, float dt) {
    const float step = rate * dt;
    return value < target ? std::min(value + step, target) : std::max(value - step, target);
}


// The arrow held with the strong button gives its effect: sideways a curl, up a rocket, otherwise plain power.
Chord strong_chord(Dir dir) { return dir == Dir::Left || dir == Dir::Right || dir == Dir::Up ? taps(2, dir) : hold(); }

// Malice turns any stroke into the one that is hardest to return.
Chord killer() { return taps(3); }

float charge_level(float held) {
    const float level = std::clamp((held - kHoldTime) / kChargeTime, 0.0f, 1.0f);
    return held - kHoldTime > kChargeTime + kOverholdTime ? 0.5f : level;
}

}

void Controller::forget() {
    count_ = 0;
    gap_ = 0.0f;
    held_ = 0.0f;
    charging_ = false;
    dir_ = Dir::None;
    malice_ = false;
}

Dir Controller::direction_at_press(Dir held) const { return held != Dir::None ? held : recent_age_ <= kRecentDirection ? recent_ : Dir::None; }

Chord Controller::chord_of(int count) const { return malice_ ? killer() : taps(static_cast<std::uint8_t>(std::clamp(count, 1, 3)), dir_); }

// A third tap is the last there is. Otherwise the stroke waits only while another tap could still arrive and be swung in time.
bool Controller::hurried(int count, float contact) const {
    if (count >= 3) return true;
    const float next_tap = contact - std::max(0.0f, kRetap - since_press_);
    return next_tap <= latest_commit(kMoves[move_for(chord_of(count + 1))]) + kSlack;
}

Command Controller::update(Pad pad, Window window, float dt, float contact) {
    Command out;

    if (pad.dir != Dir::None) {
        recent_ = pad.dir;
        recent_age_ = 0.0f;
    } else {
        recent_age_ += dt;
    }

    const bool pressed = pad.action && !down_;
    const bool released = !pad.action && down_;
    down_ = pad.action;
    const bool jump_pressed = pad.jump && !jump_down_;
    jump_down_ = pad.jump;
    const bool light_pressed = pad.light && !light_down_;
    const bool block_pressed = pad.block && !block_down_;
    light_down_ = pad.light;
    block_down_ = pad.block;

    if (pad.malice) malice_ = true;

    tendency_x_ = approach(tendency_x_, std::clamp(pad.lean_x, -1.0f, 1.0f), kLeanRate, dt);
    tendency_z_ = approach(tendency_z_, std::clamp(pad.lean_z, -1.0f, 1.0f), kLeanRate, dt);
    out.tendency_x = tendency_x_;
    out.tendency_z = tendency_z_;

    hopping_ += dt;
    if (window != Window::Busy && pad.jump && (jump_pressed || hopping_ >= kHopRepeat)) {
        out.jump = true;
        hopping_ = 0.0f;
    }

    if (window == Window::Busy) {
        forget();
        strong_down_ = false;
        spent_ = pad.action || pad.strong;
        return out;
    }

    if (spent_) {
        spent_ = pad.action || pad.strong;
        return out;
    }

    const bool strong_pressed = pad.strong && !strong_down_;
    const bool strong_released = !pad.strong && strong_down_;
    strong_down_ = pad.strong;
    if (strong_pressed) {
        forget();
        malice_ = pad.malice;
        strong_held_ = 0.0f;
        strong_dir_ = direction_at_press(pad.dir);
    }
    if (pad.strong) {
        strong_held_ += dt;
        out.charging = true;
        out.charge_chord = malice_ ? killer() : strong_chord(strong_dir_);
        out.charge = charge_level(strong_held_ + kHoldTime);
        out.restless = strong_held_ > kChargeTime + kOverholdTime;
        return out;
    }
    if (strong_released) {
        if (window == Window::Near) {
            out.commit = true;
            out.chord = malice_ ? killer() : strong_chord(strong_dir_);
            malice_ = false;
            out.charge = charge_level(strong_held_ + kHoldTime);
        }
        return out;
    }

    if (window == Window::Far) {
        if (count_ > 0 || charging_) forget();
        return out;
    }

    if (light_pressed || block_pressed) {
        const Dir dir = direction_at_press(pad.dir);
        out.commit = true;
        const bool dirty_one = pad.malice;
        out.chord = block_pressed ? (dirty_one ? block_key() : taps(1, Dir::Down)) : dirty_one ? taps(2, Dir::Down) : dir == Dir::Left || dir == Dir::Right ? light(dir) : taps(1, dir);
        forget();
        return out;
    }

    since_press_ = pressed ? 0.0f : since_press_ + dt;
    if (pressed) {
        if (count_ == 0) dir_ = direction_at_press(pad.dir);
        held_ = 0.0f;
        gap_ = 0.0f;
    }

    const int taps_now = count_ + (pad.action ? 1 : 0);
    if (taps_now > 0 && !charging_ && held_ < kHoldTime && hurried(taps_now, contact)) {
        count_ = taps_now;
        spent_ = pad.action;
        return finish();
    }

    if (pad.action) {
        held_ += dt;
        if (held_ >= kHoldTime) {
            if (count_ > 0) {
                out = finish();
                spent_ = true;
                return out;
            }
            charging_ = true;
        }
        out.charging = charging_;
        out.charge_chord = malice_ ? killer() : hold(dir_);
        out.charge = charging_ ? charge_level(held_) : 0.0f;
        out.restless = charging_ && held_ - kHoldTime > kChargeTime + kOverholdTime;
        return out;
    }

    if (released) {
        if (charging_) {
            out.commit = true;
            out.chord = malice_ ? killer() : hold(dir_);
            out.charge = charge_level(held_);
            forget();
            return out;
        }
        ++count_;
        gap_ = 0.0f;
        held_ = 0.0f;
        return out;
    }

    if (count_ > 0) {
        gap_ += dt;
        if (gap_ >= kChordGap) out = finish();
    }
    return out;
}

Command Controller::finish() {
    Command out;
    out.commit = true;
    out.chord = chord_of(count_);
    out.tendency_x = tendency_x_;
    out.tendency_z = tendency_z_;
    forget();
    return out;
}

}
