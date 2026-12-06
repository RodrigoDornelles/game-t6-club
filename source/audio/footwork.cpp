#include "t6club/audio/footwork.hpp"

#include <algorithm>

namespace T6::audio {

namespace {

constexpr float kTopSpeed = 6.0f;
constexpr float kTopBrake = 20.0f;
constexpr float kTopLanding = 3.0f;
constexpr float kTopStart = 3.0f;
// Left and right foot sit this far either side of the body (m) and a hair apart in pitch.
constexpr float kFootOffset = 0.08f;
constexpr float kFootPitch = 0.02f;
constexpr float kPerBurstDetune = 0.05f;
constexpr float kContactHush = 0.15f;

float unit(float v) { return std::clamp(v, 0.0f, 1.0f); }

}

Features features_of(const Motion& m) {
    const float after = m.speed > 0.05f ? m.speed_after / m.speed : 1.0f;
    return {1.0f,
            unit(m.speed / kTopSpeed),
            unit(m.turn / kPi),
            unit(m.lateral),
            unit(m.brake / kTopBrake),
            unit(m.landing / kTopLanding),
            unit(1.0f - after),
            unit(m.effort),
            unit((m.speed_after - m.speed) / kTopStart)};
}

Footwork classify(const Motion& motion) {
    const Features f = features_of(motion);
    std::size_t best = 0;
    float best_score = -1.0e9f;
    for (std::size_t i = 0; i < kFootworkCount; ++i) {
        float score = 0.0f;
        for (std::size_t k = 0; k < kFeatureCount; ++k) score += kFootworkWeights[i][k] * f[k];
        if (score > best_score) {
            best_score = score;
            best = i;
        }
    }
    return static_cast<Footwork>(best);
}

Plan plan(const Motion& m, Footwork type) {
    const FootworkSpec& s = kFootwork[static_cast<std::size_t>(type)];
    Rng rng(m.seed ^ 0x6F6F7457u);
    const float vigour = unit(0.65f * unit(m.speed / kTopSpeed) + 0.35f * m.effort);
    const float hush = 1.0f / (1.0f + kContactHush * static_cast<float>(std::max(m.contacts - 1, 0)));
    const float base_pitch = s.pitch * (1.0f + s.pitch_speed * (vigour - 0.5f) * 2.0f) * (1.0f + kFootPitch * static_cast<float>(m.side)) * rng.around(0.06f);
    const float length = lerp(s.length_ms[0], s.length_ms[1], unit(0.7f * vigour + 0.3f * rng.uniform())) * 0.001f;
    const float level = s.level * (0.6f + 0.4f * vigour) * hush;
    const std::size_t range = s.bursts[1] - s.bursts[0];
    const std::size_t extra = range > 0 && m.contacts > 1 ? 1 : 0;
    const std::size_t count = s.bursts[0] + static_cast<std::size_t>(rng.uniform() * static_cast<float>(range + 1)) + extra;

    Plan p;
    p.type = type;
    p.count = std::clamp<std::size_t>(count, 1, kMaxBursts);
    float t = 0.0f, gain = 1.0f;
    for (std::size_t i = 0; i < p.count; ++i) {
        p.bursts[i] = {t,
                       length * rng.around(0.18f) * (i == 0 ? 1.0f : 0.85f),
                       base_pitch * rng.around(i == 0 ? 0.02f : kPerBurstDetune),
                       level * gain,
                       std::clamp(0.8f + 2.4f * vigour, 0.5f, 4.0f) * rng.around(0.15f),
                       std::clamp(s.pressure * (0.75f + 0.25f * m.effort + 0.1f * rng.noise()), 0.2f, 1.0f),
                       s.glide * rng.around(0.35f),
                       s.chirp * rng.around(0.2f),
                       s.kick * rng.around(0.3f),
                       s.bright * rng.around(0.04f),
                       m.x + static_cast<float>(m.side) * kFootOffset + 0.04f * rng.noise(),
                       rng.next()};
        t += p.bursts[i].length + lerp(s.gap_ms[0], s.gap_ms[1], rng.uniform()) * 0.001f;
        gain *= s.burst_decay;
    }
    return p;
}

Plan play_footwork(Mixer& mixer, const Motion& motion, Footwork type) {
    const Plan p = plan(motion, type);
    for (std::size_t i = 0; i < p.count; ++i) {
        const Burst& b = p.bursts[i];
        mixer.play(Sound::Squeak, {.x = b.x, .distance = motion.distance, .speed = b.speed, .pressure = b.pressure, .level = b.level, .pitch = b.pitch,
                                   .seed = b.seed, .length = b.length, .delay = b.delay, .glide = b.glide, .chirp = b.chirp, .kick = b.kick, .bright = b.bright});
        mixer.play(Sound::Step, {.x = b.x, .distance = motion.distance, .velocity = 0.4f + 0.5f * unit(motion.effort), .seed = b.seed + 1, .delay = b.delay});
    }
    return p;
}

Plan play_footwork(Mixer& mixer, const Motion& motion) { return play_footwork(mixer, motion, classify(motion)); }

}
