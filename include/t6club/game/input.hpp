#pragma once

#include <array>

#include "t6club/base/pointer.hpp"

namespace T6::game {

// One RetroPad. The sticks are -1..1 with x to the right and y up.
struct PadState {
    bool dpad_up = false;
    bool dpad_down = false;
    bool dpad_left = false;
    bool dpad_right = false;
    float stick_x = 0.0f;
    float stick_y = 0.0f;
    bool action = false;
    bool strong = false;
    bool light = false;
    bool block = false;
    bool jump = false;
    bool malice = false;
    bool start = false;
};

inline constexpr std::size_t kPadPorts = 2;

// One pad per port (port 0 is also the keyboard), the mouse or finger (it plays Home in a match, see game/gesture.hpp), then what the
// camera and the preview scene read.
struct Input {
    std::array<PadState, kPadPorts> pads;
    base::Pointer pointer;
    float orbit = 0.0f;
    float tilt = 0.0f;
    float zoom = 0.0f;
    bool pick_home_skin = false;
    bool pick_away_skin = false;
    bool tune_next_player = false;
    bool tune_next_trait = false;
    bool tune_down = false;
    bool tune_up = false;
    bool toggle_skirt = false;
    bool fit_home = false;
    bool fit_away = false;
    std::array<float, 5> adjust{};
    bool aggression_up = false;
    bool aggression_down = false;
};

}
