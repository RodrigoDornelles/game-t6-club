#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace T6::audio {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTau = 2.0f * kPi;

// Samples rendered between two updates of the per-voice control values (pan, pitch, gains), about 1.5 ms at 44.1 kHz.
inline constexpr std::size_t kChunk = 64;

// Counter-based hash generator: any seed, including adjacent ones, gives an unrelated stream, and the state is a single word.
struct Rng {
    std::uint32_t state;

    constexpr explicit Rng(std::uint32_t seed = 1) : state(seed) {}

    constexpr std::uint32_t next() {
        state += 0x9E3779B9u;
        std::uint32_t x = state;
        x ^= x >> 16;
        x *= 0x7FEB352Du;
        x ^= x >> 15;
        x *= 0x846CA68Bu;
        x ^= x >> 16;
        return x;
    }
    constexpr float uniform() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }
    constexpr float noise() { return 2.0f * uniform() - 1.0f; }
    // 1 + amount * U(-1, 1): a multiplicative variation around 1.
    constexpr float around(float amount) { return 1.0f + amount * noise(); }
};

constexpr float smoothstep(float lo, float hi, float x) {
    const float t = std::clamp((x - lo) / (hi - lo), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

constexpr float lerp(float a, float b, float t) { return a + (b - a) * t; }

inline float semitones(float n) { return std::exp2(n * (1.0f / 12.0f)); }

// exp(-1 / tau_samples): the per-sample factor of a decay with time constant tau.
inline float decay_per_sample(float seconds, float sample_rate) { return std::exp(-1.0f / (seconds * sample_rate)); }

// One-pole low-pass coefficient for y += a (x - y).
inline float lowpass_coefficient(float cutoff, float sample_rate) {
    return 1.0f - std::exp(-kTau * std::min(cutoff, 0.45f * sample_rate) / sample_rate);
}

struct OnePole {
    float y = 0.0f;
    float tick(float x, float a) { return y += a * (x - y); }
};

// Transposed direct form II; the constant-peak-gain band-pass of the RBJ cookbook: H(s) = (s/Q) / (s^2 + s/Q + 1).
struct Biquad {
    float b0 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    static Biquad band_pass(float freq, float q, float sample_rate) {
        const float w = kTau * std::min(freq, 0.45f * sample_rate) / sample_rate;
        const float alpha = std::sin(w) / (2.0f * q);
        const float inv = 1.0f / (1.0f + alpha);
        return {alpha * inv, -alpha * inv, -2.0f * std::cos(w) * inv, (1.0f - alpha) * inv};
    }

    void set_band_pass(float freq, float q, float sample_rate) {
        const Biquad c = band_pass(freq, q, sample_rate);
        b0 = c.b0;
        b2 = c.b2;
        a1 = c.a1;
        a2 = c.a2;
    }

    float tick(float x) {
        const float y = b0 * x + z1;
        z1 = -a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

namespace detail {

constexpr double taylor_sine(double x) {
    double term = x, sum = x;
    for (int n = 1; n < 10; ++n) {
        term *= -x * x / ((2 * n) * (2 * n + 1));
        sum += term;
    }
    return sum;
}

// sin(2 pi t) for t in [0, 1), folded into the first quarter turn where the Taylor series is accurate to 1e-12.
constexpr double sine_turns(double t) {
    double sign = 1.0;
    if (t >= 0.5) {
        t -= 0.5;
        sign = -1.0;
    }
    if (t > 0.25) t = 0.5 - t;
    return sign * taylor_sine(6.283185307179586 * t);
}

inline constexpr std::size_t kSineSize = 1024;

constexpr std::array<float, kSineSize + 1> make_sine_table() {
    std::array<float, kSineSize + 1> table{};
    for (std::size_t i = 0; i <= kSineSize; ++i) table[i] = static_cast<float>(sine_turns(static_cast<double>(i) / kSineSize - (i == kSineSize ? 1.0 : 0.0)));
    return table;
}

inline constexpr auto kSineTable = make_sine_table();

}

// sin(2 pi turns) for turns in [0, 1), by linear interpolation in a 1024-entry table: error below 5e-6, and no libm call (a float
// floor is one on ARMv7) in the inner loops.
inline float sine(float turns) {
    const float x = turns * static_cast<float>(detail::kSineSize);
    const auto i = static_cast<std::size_t>(x);
    const float f = x - static_cast<float>(i);
    return detail::kSineTable[i] + f * (detail::kSineTable[i + 1] - detail::kSineTable[i]);
}

// Rational tanh, exact to 2% for |x| < 3.
constexpr float fast_tanh(float x) {
    x = std::clamp(x, -3.0f, 3.0f);
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

// Linear below the knee, then a tanh shoulder that approaches 1 asymptotically: stacking voices bends instead of clipping.
constexpr float soft_limit(float x, float knee = 0.6f) {
    const float a = x < 0.0f ? -x : x;
    if (a <= knee) return x;
    const float y = knee + (1.0f - knee) * fast_tanh((a - knee) / (1.0f - knee));
    return x < 0.0f ? -y : y;
}

// 0..100 slider to linear gain: squared, so the middle of the slider is -12 dB and zero is silence.
constexpr float volume_gain(int percent) {
    const float v = static_cast<float>(std::clamp(percent, 0, 100)) * 0.01f;
    return v * v;
}

struct Pan {
    float left, right;
};

// Equal power: left^2 + right^2 = 1. position is -1 (left) to +1 (right).
inline Pan equal_power(float position) {
    const float angle = (std::clamp(position, -1.0f, 1.0f) + 1.0f) * (kPi * 0.25f);
    return {std::cos(angle), std::sin(angle)};
}

}
