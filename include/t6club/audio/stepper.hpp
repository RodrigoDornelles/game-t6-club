#pragma once

#include <cstdint>

#include "t6club/audio/mixer.hpp"

namespace T6::audio {

// The squeak of one player's shoes: it lasts as long as a foot is dragged or slid over the floor and follows how hard it rubs.
class Stepper {
public:
    // The friction (m/s) below which the shoe is silent, and the one at which the squeak is at its loudest.
    void set_limits(float rubbing, float full) {
        rubbing_ = rubbing;
        full_ = full;
    }

    // `friction` is how fast the shoe rubs the floor (m/s), `x` where the player is across the table, `distance` how far from the listener.
    void update(Mixer& mixer, float friction, float x, float distance, std::uint32_t seed);

private:
    float rubbing_ = 0.3f;
    float full_ = 4.3f;
    SlideId slide_{};
};

}
