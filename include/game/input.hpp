#pragma once

#include <array>

namespace pingping::game {

struct Input {
    float orbit = 0.0f;
    float tilt = 0.0f;
    float move_x = 0.0f;
    float move_y = 0.0f;
    float zoom = 0.0f;
    bool dpad_up = false;
    bool dpad_down = false;
    bool dpad_left = false;
    bool dpad_right = false;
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
    bool attack = false;
    bool strong = false;
    bool light = false;
    bool block = false;
    bool jump = false;
    bool malice = false;
    bool toggle_human = false;
    bool aggression_up = false;
    bool aggression_down = false;
};

}
