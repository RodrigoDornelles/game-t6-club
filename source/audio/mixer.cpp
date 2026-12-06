#include "t6club/audio/mixer.hpp"

#include <cmath>

namespace T6::audio {

namespace {

// Held slides count four times louder when a voice must be stolen, so a running slide outlives one-shots of the same level.
constexpr float kHeldBonus = 4.0f;
constexpr float kLevelFloor = 0.001f;
// Per chunk, how fast a bus gain follows its slider (about 20 ms).
constexpr float kBusSmooth = 0.07f;
// A gain this close to its slider value snaps to it, so a slider at 0 is exact silence.
constexpr float kSettled = 1.0e-5f;
constexpr std::uint32_t kIndexBits = 8;

constexpr float kDitherLsb = 1.0f / 32768.0f;

}

Mixer::Mixer(float sample_rate) : sample_rate_(sample_rate) {
    for (std::size_t c = 0; c < kChannelCount; ++c) gain_[c] = volume_gain(volume_[c]);
}

void Mixer::set_volume(Channel channel, int percent) { volume_[static_cast<std::size_t>(channel)] = std::clamp(percent, 0, 100); }

void Mixer::set_music(MusicSource source, void* context) {
    music_ = source;
    music_context_ = context;
}

Mixer::Voice& Mixer::allocate(Channel bus, const Event& event, std::size_t wait) {
    Voice* pick = &voices_[0];
    float worst = 1.0e30f;
    for (Voice& v : voices_) {
        if (!v.active) {
            pick = &v;
            break;
        }
        const float age_s = static_cast<float>(v.age) / sample_rate_;
        const float score = (v.loudness + kLevelFloor) * (v.held ? kHeldBonus : 1.0f) / (1.0f + age_s);
        if (score < worst) {
            worst = score;
            pick = &v;
        }
    }
    Voice& v = *pick;
    v.spatial.reset();
    v.where = {event.x, event.distance, event.level};
    v.bus = bus;
    v.generation = (v.generation + 1) & 0xFFFFFFu;
    v.age = 0;
    v.wait = wait;
    v.loudness = 1.0f;
    v.active = true;
    v.held = false;
    return v;
}

void Mixer::spawn_impact(const ImpactSpec& spec, Channel bus, const Event& event, float pitch, float level, std::size_t wait, std::uint32_t seed) {
    Voice& v = allocate(bus, event, wait);
    v.where.level = event.level * level;
    v.is_squeak = false;
    v.impact.start(spec, event.velocity, pitch, seed, sample_rate_);
}

Mixer::Voice& Mixer::spawn_squeak(const Event& event, float length, float level) {
    Voice& v = allocate(Channel::Shoes, event, static_cast<std::size_t>(event.delay * sample_rate_));
    v.where.level = event.level * level;
    v.is_squeak = true;
    v.held = length < 0.0f;
    v.squeak.start(kSqueak, event.speed, event.pressure, length, event.seed, sample_rate_,
                   {.pitch = event.pitch, .glide = event.glide, .rise = event.chirp, .kick = event.kick, .bright = event.bright});
    return v;
}

void Mixer::play(Sound sound, const Event& event) {
    const SoundDef& def = kSoundDefs[static_cast<std::size_t>(sound)];
    Rng rng(event.seed ^ 0x5BD1E995u);
    switch (def.kind) {
    case Kind::Impact:
        spawn_impact(*def.impact, def.bus, event, event.pitch, 1.0f, 0, event.seed);
        break;
    case Kind::Cue:
        for (std::size_t i = 0; i < def.cue->count; ++i) {
            const Note& n = def.cue->notes[i];
            const float pitch = degree_pitch(n.degree + event.step) * event.pitch;
            spawn_impact(*n.timbre, def.bus, event, pitch, n.level, static_cast<std::size_t>(n.delay * sample_rate_), event.seed + static_cast<std::uint32_t>(i));
        }
        break;
    case Kind::Squeak:
        spawn_squeak(event, event.length > 0.0f ? event.length : lerp(kSqueak.min_ms, kSqueak.max_ms, rng.uniform()) * 0.001f, 1.0f);
        break;
    case Kind::Plant:
        spawn_squeak(event, lerp(0.06f, 0.13f, rng.uniform()), 0.8f);
        spawn_impact(*def.impact, def.bus, event, event.pitch, 1.0f, static_cast<std::size_t>(event.delay * sample_rate_), event.seed + 7);
        break;
    }
}

SlideId Mixer::start_slide(const Event& event) {
    const Voice& v = spawn_squeak(event, -1.0f, 1.0f);
    const auto index = static_cast<std::uint32_t>(&v - voices_.data());
    return SlideId{(v.generation << kIndexBits) | (index + 1)};
}

Mixer::Voice* Mixer::find(SlideId id) {
    const std::uint32_t index = (id.value & ((1u << kIndexBits) - 1)) - 1;
    if (id.value == 0 || index >= kVoices) return nullptr;
    Voice& v = voices_[index];
    return v.active && v.held && v.generation == (id.value >> kIndexBits) ? &v : nullptr;
}

void Mixer::update_slide(SlideId id, float speed, float x, float pressure) {
    if (Voice* v = find(id)) {
        v->squeak.set(speed, pressure);
        v->where.x = x;
    }
}

void Mixer::stop(SlideId id) {
    if (Voice* v = find(id)) {
        v->squeak.release();
        v->held = false;
    }
}

void Mixer::stop_all() {
    for (Voice& v : voices_) v.active = false;
}

std::size_t Mixer::active_voices() const {
    std::size_t n = 0;
    for (const Voice& v : voices_) n += v.active ? 1 : 0;
    return n;
}

void Mixer::chunk(float* out, std::size_t n) {
    for (auto& b : bus_) std::fill_n(b.begin(), 2 * n, 0.0f);

    for (Voice& v : voices_) {
        if (!v.active) continue;
        std::size_t skip = std::min(v.wait, n);
        v.wait -= skip;
        std::fill_n(mono_.begin(), skip, 0.0f);
        const bool more = skip == n || (v.is_squeak ? v.squeak.render(mono_.data() + skip, n - skip) : v.impact.render(mono_.data() + skip, n - skip));
        const float peak = v.spatial.process(mono_.data(), n, v.where, sample_rate_, bus_[static_cast<std::size_t>(v.bus)].data());
        v.loudness = std::max(peak, v.loudness * 0.98f);
        v.age += n;
        v.active = more;
    }

    if (music_ != nullptr) {
        auto& m = bus_[static_cast<std::size_t>(Channel::Music)];
        std::array<float, 2 * kChunk> scratch{};
        music_(music_context_, scratch.data(), n);
        for (std::size_t i = 0; i < 2 * n; ++i) m[i] += scratch[i];
    }

    std::array<float, kChannelCount> from = gain_;
    for (std::size_t c = 0; c < kChannelCount; ++c) {
        const float target = volume_gain(volume_[c]);
        gain_[c] += (target - gain_[c]) * kBusSmooth;
        if (std::abs(target - gain_[c]) < kSettled) gain_[c] = target;
    }
    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i + 1) / static_cast<float>(n);
        const auto g = [&](std::size_t c) { return lerp(from[c], gain_[c], t); };
        const float master = g(static_cast<std::size_t>(Channel::Master));
        for (std::size_t ch = 0; ch < 2; ++ch) {
            float sum = 0.0f;
            for (std::size_t c = 1; c < kChannelCount; ++c) sum += bus_[c][2 * i + ch] * g(c);
            out[2 * i + ch] = soft_limit(sum * master);
        }
    }
}

void Mixer::render(float* stereo, std::size_t frames) {
    for (std::size_t done = 0; done < frames; done += kChunk) {
        const std::size_t n = std::min(kChunk, frames - done);
        chunk(stereo + 2 * done, n);
    }
}

void Mixer::render(std::int16_t* stereo, std::size_t frames) {
    std::array<float, 2 * kChunk> block;
    for (std::size_t done = 0; done < frames; done += kChunk) {
        const std::size_t n = std::min(kChunk, frames - done);
        chunk(block.data(), n);
        for (std::size_t i = 0; i < 2 * n; ++i) {
            const float noise = dither_enabled_ ? (dither_.uniform() - dither_.uniform()) * kDitherLsb : 0.0f;
            stereo[2 * done + i] = static_cast<std::int16_t>(std::lrint(std::clamp(block[i] + noise, -1.0f, 1.0f) * 32767.0f));
        }
    }
}

}
