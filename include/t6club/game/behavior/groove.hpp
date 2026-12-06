#pragma once

#include <array>
#include <cmath>

#include "t6club/game/side.hpp"

namespace T6::game {

// How a player moves when nothing forces them: a dance-like idle made of a few phase-locked sines. Shoulders and hips turn against each
// other (right shoulder forward, right hip back), the shoulders rise and fall while the hips slide to the same side, and the knees
// give on every second beat. A slow wander on top keeps the torso from ever standing straight up. Each player has their own numbers.
struct Groove {
    float tempo;
    float shoulder;
    float hip;
    float lift;
    float slide;
    float bounce;
    float wander;

    struct Sample {
        float shoulder_yaw;
        float hip_yaw;
        float shoulder_roll;
        float hip_slide;
        float knee_give;
        float wander_roll;
        float wander_pitch;
    };

    Sample at(float angle, float clock) const {
        return {shoulder * std::sin(angle),
                -hip * std::sin(angle),
                lift * std::sin(angle + 1.2f),
                slide * std::sin(angle + 1.7f),
                bounce * (0.5f + 0.5f * std::cos(2.0f * angle)),
                wander * (std::sin(0.31f * clock) + 0.6f * std::sin(0.77f * clock + 1.0f)),
                0.7f * wander * (std::sin(0.23f * clock + 2.0f) + 0.5f * std::sin(0.61f * clock))};
    }
};

// Home is loose and rolling, Away quicker and bouncier.
inline constexpr std::array<Groove, 2> kGrooves{
    Groove{1.15f, 0.17f, 0.13f, 0.10f, 0.024f, 0.014f, 0.045f},
    Groove{1.45f, 0.13f, 0.10f, 0.12f, 0.018f, 0.020f, 0.040f},
};

constexpr const Groove& groove_of(Side side) { return kGrooves[side == Side::Home ? 0 : 1]; }

}
