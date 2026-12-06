#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "t6club/audio/dsp.hpp"

namespace T6::audio {

// A resonance of the shoe and the varnished floor: centre, quality factor (bandwidth = freq / q) and weight.
struct Formant {
    float freq;
    float q;
    float weight;
};

inline constexpr std::size_t kSqueakPartials = 8;
inline constexpr std::size_t kSqueakPartialsB = 4;

// Rubber stick-slip on varnish, as measured on a reference clip (see NOTES.md). The slip frequency is the pitch; the spectrum of the slip
// pulse is shaped by the wide formants. A noisy burst (stick) opens the sound and dies into a thinner tonal ring, and the whole thing is
// amplitude-modulated by the slip chatter, so the sound is rubbery rather than a whistle.
struct SqueakSpec {
    float f_base;             // slip rate at pitch factor 1, Hz
    float pitch_floor;        // pitch factor at zero speed ...
    float pitch_span;         // ... plus this much, approached as 1 - exp(-speed / pitch_speed)
    float pitch_speed;        // m/s
    float pitch_pressure;     // fractional pitch change per unit pressure above 0.5
    std::array<Formant, 3> formants;
    float formant_speed;      // fractional formant shift at 4 m/s
    float inharmonic;         // partial k runs at k * (1 + inharmonic * (k * k - 1))
    float second_detune;      // the second contact patch runs this much sharp and beats against the first
    float second_level;
    float partial_jitter;     // every partial wanders by this fraction on its own: sidebands and a thicker line
    float partial_noise;      // every partial's loudness is modulated by smooth random noise of this depth: noise that rides on the harmonics
    float lowpass_hz;         // two one-pole low-passes on the output keep everything above this from fizzing
    float hiss_level;         // noise through band-passes (Q hiss_q) that follow f0 and 2 f0, so it rides on the harmonics, times the loudness
    float hiss_q;
    float noise_decay_ms;     // the noise is full at the start and decays to noise_floor of itself with this time constant
    float noise_floor;
    float click_level;        // broadband tick of the grip breaking, times the loudness
    float click_freq;
    float click_ms;
    float attack_ms;
    float rise;               // the pitch starts this fraction off (negative: high, then falling) ...
    float rise_ms;            // ... and settles with this time constant
    float fall;               // on release the pitch sags by this fraction
    float release_ms;
    float flutter_hz;
    float flutter_depth;      // fractional random pitch wobble
    float am_depth;           // random loudness wobble at the same rate
    float chatter_hz;         // stick-slip chatter: the grip lets go this many times a second (scaled with the pitch factor) ...
    float chatter_am;         // ... dipping the loudness by this fraction
    float chatter_chirp;      // ... and flicking the pitch up by this fraction at each release
    float kick;               // irregular stick-slip: now and then the shoe re-grips and chirps by up to this fraction ...
    float kick_ms;            // ... decaying with this time constant
    float kick_gap_lo_ms;     // gap between chirps, random in [lo, hi]
    float kick_gap_hi_ms;
    float gate_lo;            // below this speed (m/s) nothing slips, full volume at gate_hi
    float gate_hi;
    float over_lo;            // above this speed the shoe skids and the squeal thins out, gone at over_hi
    float over_hi;
    float gain;
    float seed_pitch;         // per-voice random spread of f_base
    float seed_formant;       // and of the formant centres
    float min_ms;             // one-shot length range
    float max_ms;
};

inline constexpr SqueakSpec kSqueak{
    .f_base = 2250.0f,
    .pitch_floor = 0.80f,
    .pitch_span = 0.50f,
    .pitch_speed = 1.6f,
    .pitch_pressure = 0.10f,
    .formants = {Formant{2700.0f, 2.2f, 1.0f}, Formant{4000.0f, 3.0f, 0.42f}, Formant{5500.0f, 4.0f, 0.08f}},
    .formant_speed = 0.08f,
    .inharmonic = 0.0018f,
    .second_detune = 0.045f,
    .second_level = 0.25f,
    .partial_jitter = 0.06f,
    .partial_noise = 0.20f,
    .lowpass_hz = 6500.0f,
    .hiss_level = 8.0f,
    .hiss_q = 4.0f,
    .noise_decay_ms = 55.0f,
    .noise_floor = 0.25f,
    .click_level = 0.10f,
    .click_freq = 3500.0f,
    .click_ms = 2.5f,
    .attack_ms = 1.5f,
    .rise = -0.06f,
    .rise_ms = 20.0f,
    .fall = 0.05f,
    .release_ms = 130.0f,
    .flutter_hz = 45.0f,
    .flutter_depth = 0.10f,
    .am_depth = 0.08f,
    .chatter_hz = 90.0f,
    .chatter_am = 0.15f,
    .chatter_chirp = 0.02f,
    .kick = 0.14f,
    .kick_ms = 11.0f,
    .kick_gap_lo_ms = 55.0f,
    .kick_gap_hi_ms = 140.0f,
    .gate_lo = 0.15f,
    .gate_hi = 0.9f,
    .over_lo = 3.5f,
    .over_hi = 7.0f,
    .gain = 0.21f,
    .seed_pitch = 0.12f,
    .seed_formant = 0.07f,
    .min_ms = 100.0f,
    .max_ms = 300.0f,
};

// How one event bends the spec: footwork changes all of these at once.
struct SqueakShape {
    float pitch = 1.0f;     // multiplies the slip rate
    float glide = 0.0f;     // pitch changes by this fraction over the length of a one-shot (negative falls)
    float rise = 1.0f;      // multiplies the opening up-chirp
    float kick = 1.0f;      // multiplies the re-chirps; 0 is a single clean glide
    float bright = 1.0f;    // multiplies the formant centres
};

class Squeak {
public:
    // length_s < 0 holds the slide until release() is called.
    void start(const SqueakSpec& spec, float speed, float pressure, float length_s, std::uint32_t seed, float sample_rate, const SqueakShape& shape = {});
    void set(float speed, float pressure) {
        speed_target_ = speed;
        pressure_target_ = pressure;
    }
    void release() {
        if (release_left_ < 0.0f) release_left_ = release_samples_;
    }
    bool render(float* out, std::size_t n);

private:
    static constexpr std::size_t kSub = 64;

    void sub_block(float* out, std::size_t n);

    const SqueakSpec* spec_ = nullptr;
    SqueakShape shape_{};
    float length_ = -1.0f;
    float sample_rate_ = 44100.0f;
    float speed_ = 0.0f, pressure_ = 0.0f, speed_target_ = 0.0f, pressure_target_ = 0.0f;
    float pitch_scale_ = 1.0f, formant_scale_ = 1.0f;
    std::array<float, kSqueakPartials + kSqueakPartialsB> phase_{};
    std::array<float, kSqueakPartials + kSqueakPartialsB> inc_{}, amp_{};
    float flutter_ = 0.0f, wobble_ = 0.0f, flutter_k_ = 0.0f;
    float age_ = 0.0f;
    float chatter_phase_ = 0.0f, chatter_inc_ = 0.0f;
    float kick_ = 0.0f, kick_wait_ = 0.0f;
    float life_left_ = -1.0f;
    float release_left_ = -1.0f, release_samples_ = 1.0f;
    float attack_k_ = 0.0f;
    float attack_ = 0.0f;
    Biquad hiss_a_{}, hiss_b_{}, click_{};
    float click_env_ = 0.0f, click_decay_ = 0.0f;
    std::array<float, kSqueakPartials + kSqueakPartialsB> jitter_{}, partial_am_{}, cur_inc_{};
    float hiss_b_gain_ = 0.0f, kick_goal_ = 0.0f, click_ramp_ = 0.0f, click_ramp_step_ = 0.0f, lowpass_a_ = 0.0f;
    OnePole lowpass_1_{}, lowpass_2_{};
    Rng rng_{};
    bool done_ = true;
};

}
