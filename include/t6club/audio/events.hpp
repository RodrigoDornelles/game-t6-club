#pragma once

#include <algorithm>

#include "t6club/audio/mixer.hpp"

namespace T6::audio {

// Mirrors game::Contact for the three outcomes that make a sound.
enum class Contact : std::uint8_t { Perfect, Good, Poor };

// The ball is at x on the near or far half of the table; the far half is the table length away from the camera and the listener.
inline constexpr float kTableLength = 2.74f;
// Ball speed in m/s that counts as full velocity.
inline constexpr float kFastBall = 20.0f;

inline Event ball_event(float x, bool near_side, float ball_speed, std::uint32_t seed) {
    return {.x = x, .distance = near_side ? 0.0f : kTableLength, .velocity = std::clamp(ball_speed / kFastBall, 0.0f, 1.0f), .seed = seed};
}

// A bounce on the table; the far half rings a hair lower so the two halves are told apart.
inline void table_bounce(Mixer& mixer, float x, bool near_side, float ball_speed, std::uint32_t seed) {
    Event e = ball_event(x, near_side, ball_speed, seed);
    e.pitch = near_side ? 1.0f : 0.97f;
    mixer.play(Sound::TableBounce, e);
}

// strength is the move's 0..1 power. A mishit rings on the frame; a firm stroke is a smash.
inline void paddle_hit(Mixer& mixer, float x, bool near_side, float strength, float ball_speed, Contact contact, std::uint32_t seed) {
    Event e = ball_event(x, near_side, ball_speed, seed);
    e.velocity = std::clamp(0.5f * e.velocity + 0.5f * strength, 0.0f, 1.0f);
    const Sound sound = contact == Contact::Poor ? Sound::PaddleFrame : strength > 0.7f ? Sound::PaddleSmash : Sound::PaddlePush;
    e.level = contact == Contact::Perfect ? 1.0f : 0.85f;
    mixer.play(sound, e);
}

}
