#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "t6club/audio/dsp.hpp"
#include "t6club/audio/impact.hpp"
#include "t6club/audio/sounds.hpp"
#include "t6club/audio/spatial.hpp"
#include "t6club/audio/squeak.hpp"

namespace T6::audio {

// What the game knows about one occurrence. Unused fields keep their defaults.
struct Event {
    float x = 0.0f;           // metres across the table
    float distance = 0.0f;    // metres from the listener
    float velocity = 0.6f;    // 0..1 strength of an impact
    float speed = 1.5f;       // m/s of a slide
    float pressure = 0.7f;    // 0..1 weight on the shoe
    float level = 1.0f;       // extra gain
    float pitch = 1.0f;       // frequency multiplier
    int step = 0;             // scale degrees to transpose a menu cue
    std::uint32_t seed = 1;
    // Squeak shaping (see footwork.hpp): 0 length draws it from the seed; delay is in seconds.
    float length = 0.0f;
    float delay = 0.0f;
    float glide = 0.0f;
    float chirp = 1.0f;
    float kick = 1.0f;
    float bright = 1.0f;
};

// A handle to a held slide; stale handles (the voice finished or was stolen) are ignored.
struct SlideId {
    std::uint32_t value = 0;
    constexpr explicit operator bool() const { return value != 0; }
};

// Fills n interleaved stereo frames of music at the mixer's sample rate.
using MusicSource = void (*)(void* context, float* stereo, std::size_t frames);

inline constexpr std::size_t kVoices = 32;

class Mixer {
public:
    explicit Mixer(float sample_rate);

    void set_volume(Channel channel, int percent);
    void set_music(MusicSource source, void* context);
    // Triangular dither of one 16-bit step in the int16 output; off by default so silence stays silent.
    void set_dither(bool on) { dither_enabled_ = on; }

    void play(Sound sound, const Event& event);
    SlideId start_slide(const Event& event);
    void update_slide(SlideId id, float speed, float x, float pressure);
    void stop(SlideId id);
    void stop_all();

    void render(float* stereo, std::size_t frames);
    void render(std::int16_t* stereo, std::size_t frames);

    std::size_t active_voices() const;
    float sample_rate() const { return sample_rate_; }

private:
    struct Voice {
        Impact impact;
        Squeak squeak;
        Spatial spatial;
        Placement where;
        Channel bus = Channel::Effects;
        std::uint32_t generation = 0;
        std::size_t age = 0;
        std::size_t wait = 0;
        float loudness = 0.0f;
        bool active = false;
        bool is_squeak = false;
        bool held = false;
    };

    Voice& allocate(Channel bus, const Event& event, std::size_t wait);
    Voice* find(SlideId id);
    void spawn_impact(const ImpactSpec& spec, Channel bus, const Event& event, float pitch, float level, std::size_t wait, std::uint32_t seed);
    Voice& spawn_squeak(const Event& event, float length, float level);
    void chunk(float* out, std::size_t n);

    float sample_rate_;
    std::array<Voice, kVoices> voices_{};
    std::array<int, kChannelCount> volume_{100, 100, 100, 100};
    std::array<float, kChannelCount> gain_{1.0f, 1.0f, 1.0f, 1.0f};
    std::array<std::array<float, 2 * kChunk>, kChannelCount> bus_{};
    std::array<float, kChunk> mono_{};
    MusicSource music_ = nullptr;
    void* music_context_ = nullptr;
    Rng dither_{12345};
    bool dither_enabled_ = false;
};

}
