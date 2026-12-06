#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "t6club/audio/dsp.hpp"

namespace T6::audio {

// One damped sinusoid of a struck body: amp * exp(-6.9 t / t60) * sin(2 pi freq t). tilt makes it louder at high velocity:
// amp scales with velocity^tilt, so a hard hit is brighter (the contact is shorter and excites the upper modes).
struct Mode {
    float freq;
    float amp;
    float t60;
    float tilt;
};

// The contact itself: noise through a band-pass, with an exponential envelope of time constant decay_ms.
struct Click {
    float freq;
    float q;
    float decay_ms;
    float amp;
};

inline constexpr std::size_t kMaxModes = 6;

// A struck object. freq values are for pitch 1. velocity_decay shortens the decay of a hard hit (t60 *= 1 - velocity_decay *
// (velocity - 0.5)). With bounces > 0 the object is struck again after `gap` seconds, and again after gap * ratio ..., each strike
// ratio times as loud: a ball losing energy on the floor.
struct ImpactSpec {
    std::array<Mode, kMaxModes> modes;
    Click click;
    float gain;
    float detune;
    float velocity_decay;
    std::uint8_t bounces = 0;
    float ratio = 0.0f;
    float gap = 0.0f;
};

// Hollow celluloid shell on a hard table: a dry click, the shell's ring around 2.3 kHz and a faint table thump.
inline constexpr ImpactSpec kTableBounce{
    {Mode{250.0f, 0.12f, 0.070f, 0.3f}, Mode{1250.0f, 0.50f, 0.038f, 0.6f}, Mode{2350.0f, 1.00f, 0.032f, 0.8f},
     Mode{3350.0f, 0.70f, 0.026f, 1.2f}, Mode{4950.0f, 0.40f, 0.018f, 1.6f}, Mode{6900.0f, 0.18f, 0.011f, 2.0f}},
    Click{5200.0f, 1.2f, 0.9f, 0.55f}, 0.50f, 0.012f, 0.3f};

// Rubber over wood, duller and lower: a short soft thud, the blade's body modes and a tiny wood tick.
inline constexpr ImpactSpec kPaddlePush{
    {Mode{190.0f, 0.45f, 0.055f, 0.2f}, Mode{540.0f, 0.60f, 0.042f, 0.4f}, Mode{1150.0f, 1.00f, 0.032f, 0.7f},
     Mode{1850.0f, 0.50f, 0.022f, 1.0f}, Mode{2950.0f, 0.24f, 0.013f, 1.4f}, Mode{4100.0f, 0.12f, 0.007f, 1.8f}},
    Click{2300.0f, 0.8f, 2.2f, 0.60f}, 0.50f, 0.015f, 0.3f};

// Same body struck hard: more top end, a sharper click, louder and shorter.
inline constexpr ImpactSpec kPaddleSmash{
    {Mode{210.0f, 0.40f, 0.040f, 0.2f}, Mode{600.0f, 0.60f, 0.032f, 0.4f}, Mode{1300.0f, 1.00f, 0.024f, 0.7f},
     Mode{2200.0f, 0.70f, 0.017f, 1.0f}, Mode{3500.0f, 0.45f, 0.011f, 1.4f}, Mode{5200.0f, 0.28f, 0.007f, 1.8f}},
    Click{3400.0f, 0.9f, 1.4f, 0.90f}, 0.55f, 0.015f, 0.4f};

// A mishit on the frame: wood, dull and quick, nearly no rubber.
inline constexpr ImpactSpec kPaddleFrame{
    {Mode{420.0f, 0.50f, 0.030f, 0.3f}, Mode{960.0f, 1.00f, 0.025f, 0.6f}, Mode{1700.0f, 0.60f, 0.018f, 0.9f},
     Mode{2650.0f, 0.30f, 0.012f, 1.2f}, Mode{}, Mode{}},
    Click{1800.0f, 1.0f, 1.2f, 0.50f}, 0.55f, 0.02f, 0.2f};

// The ball clipping the net cord or the table edge: a tiny dry tick.
inline constexpr ImpactSpec kNetCord{
    {Mode{720.0f, 0.30f, 0.020f, 0.4f}, Mode{3800.0f, 1.00f, 0.009f, 0.8f}, Mode{6200.0f, 0.45f, 0.006f, 1.0f}, Mode{}, Mode{}, Mode{}},
    Click{6000.0f, 1.5f, 0.5f, 0.45f}, 0.32f, 0.02f, 0.2f};

// A ball on the floor: the same shell on a duller surface, bouncing six more times with 0.6 of the energy each.
inline constexpr ImpactSpec kFloorBounce{
    {Mode{600.0f, 0.40f, 0.035f, 0.3f}, Mode{1400.0f, 1.00f, 0.020f, 0.7f}, Mode{2900.0f, 0.50f, 0.012f, 1.0f}, Mode{4300.0f, 0.18f, 0.007f, 1.4f},
     Mode{}, Mode{}},
    Click{3600.0f, 1.0f, 1.0f, 0.50f}, 0.30f, 0.02f, 0.2f, 6, 0.62f, 0.30f};

// Level of every footstep, the one number to turn: 0 silences them. A dry tick of a sole on the floor, barely there under the squeak.
inline constexpr float kStep = 0.048f;

// A dry sole tick: a muffled click and one short low knock, nothing that rings.
inline constexpr ImpactSpec kStepSpec{
    {Mode{170.0f, 0.35f, 0.022f, 0.4f}, Mode{480.0f, 0.20f, 0.010f, 0.8f}, Mode{}, Mode{}, Mode{}, Mode{}},
    Click{1500.0f, 0.7f, 1.2f, 1.00f}, kStep, 0.04f, 0.1f};

class Impact {
public:
    // pitch multiplies every frequency. Returns the length of the sound in samples.
    std::size_t start(const ImpactSpec& spec, float velocity, float pitch, std::uint32_t seed, float sample_rate);
    // Writes n samples (zeros once finished); false when nothing more will come.
    bool render(float* out, std::size_t n);

private:
    struct State {
        float c1 = 0.0f, c2 = 0.0f, y1 = 0.0f, y2 = 0.0f, amp = 0.0f, sin_w = 0.0f;
    };

    void strike(float scale);

    std::array<State, kMaxModes> modes_{};
    Biquad click_filter_{};
    float click_env_ = 0.0f, click_decay_ = 0.0f, click_amp_ = 0.0f;
    float gain_ = 0.0f;
    std::uint8_t bounces_left_ = 0;
    float ratio_ = 0.0f, next_scale_ = 1.0f;
    std::size_t gap_ = 0, until_next_ = 0, remaining_ = 0;
    float gap_ratio_ = 1.0f;
    Rng rng_{};
};

}
