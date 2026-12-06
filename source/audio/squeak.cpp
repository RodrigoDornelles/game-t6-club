#include "t6club/audio/squeak.hpp"

#include <cmath>

namespace T6::audio {

namespace {

// Resonance curve of a formant sampled at f: 1 / (1 + ((f - centre) / half_bandwidth)^2), the shape of a second-order resonator.
// Partials fade out smoothly between these two frequencies instead of being cut, so a rising pitch never makes one pop out of existence.
constexpr float kFadeLo = 5500.0f;
constexpr float kFadeHi = 7500.0f;
constexpr float kTopPartial = 9000.0f;

float lorentz(float f, const Formant& form, float shift) {
    const float centre = form.freq * shift;
    const float x = (f - centre) * (2.0f * form.q / centre);
    return form.weight / (1.0f + x * x);
}

}

void Squeak::start(const SqueakSpec& spec, float speed, float pressure, float length_s, std::uint32_t seed, float sample_rate, const SqueakShape& shape) {
    spec_ = &spec;
    shape_ = shape;
    length_ = length_s;
    sample_rate_ = sample_rate;
    rng_ = Rng(seed);
    speed_ = speed_target_ = speed;
    pressure_ = pressure_target_ = pressure;
    pitch_scale_ = rng_.around(spec.seed_pitch);
    formant_scale_ = rng_.around(spec.seed_formant) * shape.bright;
    phase_ = {};
    for (float& p : phase_) p = rng_.uniform();
    amp_ = {};
    inc_ = {};
    flutter_ = wobble_ = 0.0f;
    flutter_k_ = lowpass_coefficient(spec.flutter_hz, sample_rate / kSub);
    age_ = 0.0f;
    chatter_phase_ = rng_.uniform();
    kick_ = 0.0f;
    kick_wait_ = lerp(spec.kick_gap_lo_ms, spec.kick_gap_hi_ms, rng_.uniform()) * 0.001f * sample_rate;
    attack_ = 0.0f;
    attack_k_ = 1.0f - decay_per_sample(spec.attack_ms * 0.001f, sample_rate);
    life_left_ = length_s < 0.0f ? -1.0f : length_s * sample_rate;
    release_samples_ = spec.release_ms * 0.001f * sample_rate;
    release_left_ = -1.0f;
    hiss_a_ = hiss_b_ = {};
    click_ = Biquad::band_pass(spec.click_freq, 0.7f, sample_rate);
    click_env_ = 1.0f;
    click_ramp_ = 0.0f;
    click_ramp_step_ = 1.0f / (0.0012f * sample_rate);
    lowpass_a_ = lowpass_coefficient(spec.lowpass_hz, sample_rate);
    lowpass_1_ = lowpass_2_ = {};
    partial_am_ = {};
    cur_inc_ = {};
    kick_goal_ = 0.0f;
    click_decay_ = decay_per_sample(spec.click_ms * 0.001f, sample_rate);
    jitter_ = {};
    done_ = false;
}

bool Squeak::render(float* out, std::size_t n) {
    if (done_) {
        std::fill_n(out, n, 0.0f);
        return false;
    }
    for (std::size_t i = 0; i < n; i += kSub) sub_block(out + i, std::min(kSub, n - i));
    return !done_;
}

void Squeak::sub_block(float* out, std::size_t n) {
    const SqueakSpec& sp = *spec_;
    const auto count = static_cast<float>(n);
    constexpr float kSmooth = 0.25f;

    speed_ += (speed_target_ - speed_) * kSmooth;
    pressure_ += (pressure_target_ - pressure_) * kSmooth;
    flutter_ += (rng_.noise() * sp.flutter_depth * 1.8f - flutter_) * flutter_k_;
    wobble_ += (rng_.noise() * sp.am_depth * 1.8f - wobble_) * flutter_k_;

    if (life_left_ >= 0.0f) {
        life_left_ -= count;
        if (release_left_ < 0.0f && life_left_ < release_samples_) release_left_ = std::max(life_left_, 1.0f);
    }
    float release = 1.0f;
    if (release_left_ >= 0.0f) {
        release = std::min(release_left_ / release_samples_, 1.0f);
        release_left_ -= count;
        done_ = release_left_ <= 0.0f;
    }

    kick_wait_ -= count;
    if (kick_wait_ <= 0.0f) {
        kick_goal_ = sp.kick * shape_.kick * (0.4f + 0.6f * rng_.uniform());
        kick_wait_ = lerp(sp.kick_gap_lo_ms, sp.kick_gap_hi_ms, rng_.uniform()) * 0.001f * sample_rate_;
    }
    kick_ += (kick_goal_ - kick_) * 0.4f;
    kick_goal_ *= std::exp(-count / (sp.kick_ms * 0.001f * sample_rate_));
    const float kick = kick_;

    const float t = age_;
    age_ += count / sample_rate_;
    const float bend = (1.0f - sp.rise * shape_.rise * std::exp(-t * 1000.0f / sp.rise_ms)) * (1.0f - sp.fall * (1.0f - release));
    const float glide = 1.0f + shape_.glide * (length_ > 0.0f ? std::min(t / length_, 1.0f) : 0.0f);
    const float speed_pitch = sp.pitch_floor + sp.pitch_span * (1.0f - std::exp(-speed_ / sp.pitch_speed));
    const float f0 = sp.f_base * pitch_scale_ * shape_.pitch * glide * speed_pitch * (1.0f + sp.pitch_pressure * (pressure_ - 0.5f)) * bend * (1.0f + flutter_) * (1.0f + sp.chatter_chirp * (0.5f + 0.5f * sine(chatter_phase_))) * (1.0f + kick);

    const float shift = formant_scale_ * (1.0f + sp.formant_speed * std::min(speed_ * 0.25f, 1.0f));
    const float gate = smoothstep(sp.gate_lo, sp.gate_hi, speed_) * (1.0f - smoothstep(sp.over_lo, sp.over_hi, speed_));
    const float loud = sp.gain * gate * std::pow(std::max(pressure_, 0.0f), 0.7f) * release * (1.0f + wobble_) * (1.0f + 0.5f * kick / (sp.kick * std::max(shape_.kick, 1.0f)));

    std::array<float, kSqueakPartials + kSqueakPartialsB> target{};
    float energy = 1.0e-9f;
    for (std::size_t k = 0; k < target.size(); ++k) {
        const bool second = k >= kSqueakPartials;
        const float h = static_cast<float>(second ? k - kSqueakPartials + 1 : k + 1);
        const float stretch = h * (1.0f + sp.inharmonic * (h * h - 1.0f)) * (second ? 1.0f + sp.second_detune : 1.0f);
        const float f = f0 * stretch;
        float a = 0.0f;
        partial_am_[k] += (rng_.noise() * sp.partial_noise * 1.7f - partial_am_[k]) * 0.3f;
        if (f < kTopPartial) {
            for (const Formant& form : sp.formants) a += lorentz(f, form, shift);
            a *= (1.0f - smoothstep(kFadeLo, kFadeHi, f)) * (second ? sp.second_level : 1.0f) * std::max(1.0f + partial_am_[k], 0.35f);
        }
        target[k] = a;
        energy += a * a;
        inc_[k] = f / sample_rate_;
    }
    const float norm = loud / std::sqrt(energy);

    std::array<float, kSqueakPartials + kSqueakPartialsB> da{};
    for (std::size_t k = 0; k < da.size(); ++k) da[k] = (target[k] * norm - amp_[k]) / count;

    std::array<std::size_t, kSqueakPartials + kSqueakPartialsB> live;
    std::size_t lives = 0;
    for (std::size_t k = 0; k < da.size(); ++k)
        if (target[k] > 0.0f || amp_[k] != 0.0f) live[lives++] = k;

    chatter_inc_ = sp.chatter_hz * speed_pitch * (1.0f + 6.0f * flutter_) / sample_rate_;
    std::array<float, kSqueakPartials + kSqueakPartialsB> dinc{};
    for (std::size_t k = 0; k < jitter_.size(); ++k) {
        jitter_[k] += (rng_.noise() * sp.partial_jitter * 1.7f - jitter_[k]) * 0.5f;
        inc_[k] *= 1.0f + jitter_[k];
        if (cur_inc_[k] == 0.0f) cur_inc_[k] = inc_[k];
        dinc[k] = (inc_[k] - cur_inc_[k]) / count;
    }
    const float noise_env = sp.noise_floor + (1.0f - sp.noise_floor) * std::exp(-t * 1000.0f / sp.noise_decay_ms);
    hiss_a_.set_band_pass(f0, sp.hiss_q, sample_rate_);
    hiss_b_.set_band_pass(f0 * 2.0f, sp.hiss_q, sample_rate_);
    const float hiss_gain = sp.hiss_level * loud * noise_env * (0.5f + 0.5f * std::min(speed_ * 0.5f, 1.0f));
    hiss_b_gain_ = 0.5f * (1.0f - smoothstep(kFadeLo - 1000.0f, kFadeHi - 1000.0f, 2.0f * f0));
    const float click_gain = sp.click_level * loud;
    for (std::size_t i = 0; i < n; ++i) {
        float sum = 0.0f;
        for (std::size_t j = 0; j < lives; ++j) {
            const std::size_t k = live[j];
            float& p = phase_[k];
            cur_inc_[k] += dinc[k];
            p += cur_inc_[k];
            p -= p >= 1.0f ? 1.0f : 0.0f;
            amp_[k] += da[k];
            sum += amp_[k] * sine(p);
        }
        chatter_phase_ += chatter_inc_;
        chatter_phase_ -= chatter_phase_ >= 1.0f ? 1.0f : 0.0f;
        const float dip = 1.0f - sp.chatter_am * (0.5f + 0.5f * sine(chatter_phase_));
        attack_ += (1.0f - attack_) * attack_k_;
        const float noise = rng_.noise();
        const float hiss = (hiss_a_.tick(noise) + hiss_b_gain_ * hiss_b_.tick(noise)) * hiss_gain * dip;
        click_ramp_ = std::min(click_ramp_ + click_ramp_step_, 1.0f);
        const float raw = (sum + hiss) * attack_ * dip + click_.tick(rng_.noise()) * click_env_ * click_ramp_ * click_gain;
        out[i] = lowpass_2_.tick(lowpass_1_.tick(raw, lowpass_a_), lowpass_a_);
        click_env_ *= click_decay_;
    }
    for (std::size_t k = 0; k < amp_.size(); ++k) amp_[k] = target[k] * norm;
}

}
