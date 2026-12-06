#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "t6club/audio/mixer.hpp"

namespace T6::audio {

// What the body did, as plain numbers the game already has.
struct Motion {
    float speed = 0.0f;          // m/s along the floor just before
    float speed_after = 0.0f;    // m/s just after
    float turn = 0.0f;           // change of heading, radians 0..pi
    float lateral = 0.0f;        // 0 running forward/back, 1 sideways
    float brake = 0.0f;          // deceleration, m/s^2
    float landing = 0.0f;        // vertical speed at touchdown, m/s
    float effort = 0.5f;         // 0..1 weight put into the stroke
    int side = 1;                // -1 left foot, +1 right foot
    int contacts = 1;            // floor contacts in the last half second
    float x = 0.0f;              // metres across the table
    float distance = 0.0f;       // metres from the listener
    std::uint32_t seed = 1;
};

enum class Footwork : std::uint8_t { TinyAdjust, QuickShuffle, SprintStart, HardStop, BrakingSlide, Pivot, JumpLanding };

inline constexpr std::size_t kFootworkCount = 7;
inline constexpr std::size_t kMaxBursts = 4;

// One row per footwork. Ranges are [low, high]; speed, effort and the seed pick the point inside them.
struct FootworkSpec {
    const char* name;
    std::array<float, 2> length_ms;   // one burst
    std::array<std::uint8_t, 2> bursts;
    std::array<float, 2> gap_ms;      // between bursts
    float pitch;                      // multiplier on the slip rate
    float pitch_speed;                // extra pitch at full speed and effort (fraction)
    float glide;                      // pitch change over a burst (negative falls)
    float chirp;                      // multiplier on the opening up-chirp
    float kick;                       // multiplier on the stick-slip re-chirps
    float bright;                     // multiplier on the formants
    float level;
    float burst_decay;                // each later burst is this much of the previous
    float pressure;
};

inline constexpr std::array<FootworkSpec, kFootworkCount> kFootwork{
    //          name              length_ms      bursts   gap_ms         pitch  p_spd  glide   chirp  kick  bright level  decay  press
    FootworkSpec{"tiny adjust",   {35.0f, 90.0f},  {1, 1}, {0.0f, 0.0f},   1.10f, 0.10f, 0.06f,  1.5f, 0.0f, 1.05f, 0.55f, 1.00f, 0.45f},
    FootworkSpec{"quick shuffle", {60.0f, 130.0f}, {2, 4}, {50.0f, 110.0f}, 1.04f, 0.14f, 0.04f, 1.2f, 0.0f, 1.00f, 0.65f, 0.88f, 0.50f},
    FootworkSpec{"sprint start",  {110.0f, 230.0f}, {1, 2}, {50.0f, 110.0f}, 0.97f, 0.25f, 0.18f, 1.2f, 0.4f, 0.95f, 0.75f, 0.75f, 0.70f},
    FootworkSpec{"hard stop",     {90.0f, 190.0f}, {1, 1}, {0.0f, 0.0f},   1.00f, 0.22f, -0.05f, 3.0f, 0.5f, 1.12f, 1.00f, 1.00f, 0.90f},
    FootworkSpec{"braking slide", {250.0f, 600.0f}, {1, 2}, {110.0f, 200.0f}, 0.96f, 0.28f, -0.22f, 1.0f, 1.6f, 1.00f, 0.80f, 0.70f, 0.80f},
    FootworkSpec{"pivot",         {140.0f, 300.0f}, {2, 3}, {30.0f, 70.0f}, 0.92f, 0.18f, 0.10f, 0.9f, 1.0f, 0.95f, 0.75f, 0.80f, 0.75f},
    FootworkSpec{"jump landing",  {80.0f, 170.0f}, {2, 2}, {12.0f, 45.0f},  1.06f, 0.16f, -0.08f, 1.3f, 0.3f, 1.06f, 1.10f, 0.80f, 0.95f},
};

// Features are scaled to 0..1 and the footwork with the highest weighted sum wins; a row is a footwork, a column a feature.
inline constexpr std::size_t kFeatureCount = 9;
using Features = std::array<float, kFeatureCount>;
// bias, speed, turn, lateral, brake, landing, stop, effort, start
inline constexpr std::array<Features, kFootworkCount> kFootworkWeights{
    Features{0.60f, -1.2f, -0.2f, 0.0f, -0.6f, -3.0f, -0.4f, -0.4f, -1.0f},   // tiny adjust
    Features{0.00f, 0.4f, 0.1f, 1.4f, -0.3f, -3.0f, -0.6f, 0.0f, -0.5f},      // quick shuffle
    Features{-0.10f, -0.2f, -0.3f, -0.2f, -0.8f, -3.0f, -1.2f, 0.2f, 3.0f},   // sprint start
    Features{-0.20f, 0.5f, -0.6f, -0.2f, 2.6f, -2.0f, 1.0f, 0.3f, -1.0f},     // hard stop
    Features{-0.30f, 1.6f, -0.3f, 0.3f, 0.6f, -2.0f, 0.6f, 0.1f, -1.0f},      // braking slide
    Features{-0.30f, 0.2f, 2.6f, 0.0f, -0.2f, -2.0f, -0.4f, 0.0f, -0.5f},     // pivot
    Features{-0.80f, 0.0f, 0.0f, 0.0f, 0.0f, 5.0f, 0.0f, 0.3f, 0.0f},         // jump landing
};

struct Burst {
    float delay;
    float length;
    float pitch;
    float level;
    float speed;
    float pressure;
    float glide;
    float chirp;
    float kick;
    float bright;
    float x;
    std::uint32_t seed;
};

struct Plan {
    Footwork type = Footwork::TinyAdjust;
    std::size_t count = 0;
    std::array<Burst, kMaxBursts> bursts{};
};

Features features_of(const Motion& motion);
Footwork classify(const Motion& motion);
// Expands a footwork into its bursts; deterministic in motion.seed.
Plan plan(const Motion& motion, Footwork type);
// Classifies, plans and plays: one Squeak per burst on the Shoes bus, each with a dry (nearly silent) step under it.
Plan play_footwork(Mixer& mixer, const Motion& motion);
Plan play_footwork(Mixer& mixer, const Motion& motion, Footwork type);

}
