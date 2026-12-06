#include "t6club/audio/stepper.hpp"

#include <algorithm>

namespace T6::audio {

namespace {

constexpr float kPitchSpeed = 0.35f;
constexpr float kQuietest = 0.25f;
constexpr float kFastest = 3.4f;

}

void Stepper::update(Mixer& mixer, float friction, float x, float distance, std::uint32_t seed) {
    if (friction < rubbing_) {
        if (slide_) mixer.stop(slide_);
        slide_ = {};
        return;
    }
    const float speed = std::min(friction * kPitchSpeed, kFastest);
    const float pressure = std::clamp(friction / full_, kQuietest, 1.0f);
    if (slide_) {
        mixer.update_slide(slide_, speed, x, pressure);
        return;
    }
    slide_ = mixer.start_slide({.x = x, .distance = distance, .speed = speed, .pressure = pressure, .seed = seed});
}

}
