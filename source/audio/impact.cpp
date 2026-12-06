#include "t6club/audio/impact.hpp"

#include <cmath>

namespace T6::audio {

namespace {

// exp(-6.9078 t / t60) reaches -60 dB at t60.
constexpr float kLn1000 = 6.907755f;

}

std::size_t Impact::start(const ImpactSpec& spec, float velocity, float pitch, std::uint32_t seed, float sample_rate) {
    rng_ = Rng(seed);
    velocity = std::clamp(velocity, 0.02f, 1.0f);
    const float decay_scale = 1.0f - spec.velocity_decay * (velocity - 0.5f);
    float longest = 0.0f;
    for (std::size_t i = 0; i < kMaxModes; ++i) {
        const Mode& m = spec.modes[i];
        State& s = modes_[i];
        const float detune = rng_.around(spec.detune);
        const float freq = m.freq * pitch * detune;
        const float t60 = m.t60 * decay_scale * rng_.around(0.08f);
        if (m.amp <= 0.0f || freq >= 0.45f * sample_rate) {
            s = {};
            continue;
        }
        const float r = std::exp(-kLn1000 / (t60 * sample_rate));
        const float w = kTau * freq / sample_rate;
        s.c1 = 2.0f * r * std::cos(w);
        s.c2 = r * r;
        s.sin_w = r * std::sin(w);
        s.amp = m.amp * std::pow(velocity, m.tilt) * rng_.around(0.12f);
        longest = std::max(longest, t60);
    }
    const float loudness = spec.gain * (0.25f + 0.75f * velocity);
    gain_ = loudness;
    click_amp_ = spec.click.amp * std::pow(velocity, 1.5f) * rng_.around(0.15f);
    click_filter_ = Biquad::band_pass(spec.click.freq * pitch * rng_.around(0.05f), spec.click.q, sample_rate);
    click_decay_ = decay_per_sample(spec.click.decay_ms * 0.001f, sample_rate);
    bounces_left_ = spec.bounces;
    ratio_ = spec.ratio;
    gap_ = static_cast<std::size_t>(spec.gap * sample_rate);
    gap_ratio_ = 1.0f;
    until_next_ = gap_;
    next_scale_ = spec.ratio;
    strike(1.0f);
    remaining_ = static_cast<std::size_t>((longest + 0.01f) * sample_rate);
    if (spec.bounces > 0) {
        float total = 0.0f, g = spec.gap;
        for (std::uint8_t b = 0; b < spec.bounces; ++b, g *= spec.ratio) total += g;
        remaining_ += static_cast<std::size_t>(total * sample_rate);
    }
    return remaining_;
}

void Impact::strike(float scale) {
    for (State& s : modes_) {
        s.y1 = s.amp * scale * s.sin_w;
        s.y2 = 0.0f;
    }
    click_env_ = click_amp_ * scale;
}

bool Impact::render(float* out, std::size_t n) {
    if (remaining_ == 0) {
        std::fill_n(out, n, 0.0f);
        return false;
    }
    for (std::size_t i = 0; i < n; ++i) {
        if (bounces_left_ > 0 && until_next_-- == 0) {
            strike(next_scale_);
            next_scale_ *= ratio_;
            gap_ratio_ *= ratio_;
            until_next_ = static_cast<std::size_t>(static_cast<float>(gap_) * gap_ratio_);
            --bounces_left_;
        }
        float sum = 0.0f;
        for (State& s : modes_) {
            sum += s.y1;
            const float y = s.c1 * s.y1 - s.c2 * s.y2;
            s.y2 = s.y1;
            s.y1 = y;
        }
        sum += click_filter_.tick(rng_.noise()) * click_env_;
        click_env_ *= click_decay_;
        out[i] = sum * gain_;
    }
    remaining_ = remaining_ > n ? remaining_ - n : 0;
    return remaining_ > 0;
}

}
