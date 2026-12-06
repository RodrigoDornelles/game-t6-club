#pragma once

#include <array>
#include <cstddef>

#include "t6club/audio/dsp.hpp"

namespace T6::audio {

// Where the sound is: x metres across the table (0 centre, + right), distance metres from the listener, level a plain gain.
struct Placement {
    float x = 0.0f;
    float distance = 0.0f;
    float level = 1.0f;
};

// x at which the pan is fully to one side. The table is 1.525 m wide, so players at the edges sit at about 0.54 of the pan.
inline constexpr float kPanReach = 1.4f;
// Level falls as 1 / (1 + rolloff * distance) and the top end as cutoff / (1 + cutoff_rolloff * distance).
inline constexpr float kDistanceRolloff = 0.30f;
inline constexpr float kNearCutoff = 16000.0f;
inline constexpr float kCutoffRolloff = 0.25f;
// The ear away from the source hears it up to this much later (seconds, 0.4 ms is about 14 cm of path) and this fraction darker.
inline constexpr float kMaxDelay = 0.0004f;
inline constexpr float kHeadShadow = 0.65f;

// Mono to stereo with equal-power pan, head shadow (delay + low-pass on the far ear) and distance (level + low-pass).
class Spatial {
public:
    void reset() { *this = Spatial{}; }
    // Adds n frames into the interleaved stereo buffer; returns the peak of the mono input times the louder channel gain.
    float process(const float* mono, std::size_t n, const Placement& where, float sample_rate, float* stereo);

private:
    static constexpr std::size_t kLine = 64;

    OnePole near_lp_{}, far_lp_{};
    std::array<float, kLine> line_{};
    std::size_t head_ = 0;
    Pan gain_{0.0f, 0.0f};
    bool fresh_ = true;
};

}
