#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "t6club/audio/impact.hpp"

namespace T6::audio {

// Menu sounds are the same modal bodies as the ball, tuned to a pentatonic scale (C D E G A), so any run of them is consonant.
// freq values are for C5; a note's degree picks the scale step, 5 degrees to the octave.
inline constexpr std::array<std::int8_t, 5> kPentatonic{0, 2, 4, 7, 9};

inline float degree_pitch(int degree) {
    const int octave = degree >= 0 ? degree / 5 : -((-degree + 4) / 5);
    return semitones(static_cast<float>(kPentatonic[static_cast<std::size_t>(degree - 5 * octave)] + 12 * octave));
}

// A small wooden mallet on a marimba bar: fundamental, then the bar's 3.98x and 9.9x overtones that die fast, and a tiny ball tick.
inline constexpr ImpactSpec kMallet{
    {Mode{523.25f, 1.00f, 0.55f, 0.3f}, Mode{2083.0f, 0.22f, 0.16f, 0.5f}, Mode{5180.0f, 0.06f, 0.06f, 0.8f}, Mode{}, Mode{}, Mode{}},
    Click{4200.0f, 1.0f, 0.8f, 0.22f}, 0.50f, 0.002f, 0.0f};

// Muted wood block for errors: short, low, no ring.
inline constexpr ImpactSpec kBlock{
    {Mode{330.0f, 1.00f, 0.090f, 0.3f}, Mode{810.0f, 0.50f, 0.050f, 0.5f}, Mode{1500.0f, 0.20f, 0.030f, 0.8f}, Mode{}, Mode{}, Mode{}},
    Click{1500.0f, 0.8f, 2.0f, 0.40f}, 0.45f, 0.004f, 0.0f};

// A pitched ball tick for sliders.
inline constexpr ImpactSpec kTick{
    {Mode{1300.0f, 0.60f, 0.022f, 0.3f}, Mode{2600.0f, 0.30f, 0.012f, 0.5f}, Mode{}, Mode{}, Mode{}, Mode{}},
    Click{4200.0f, 1.2f, 0.6f, 0.50f}, 0.40f, 0.003f, 0.0f};

struct Note {
    float delay;
    std::int8_t degree;
    float level;
    const ImpactSpec* timbre;
};

inline constexpr std::size_t kMaxNotes = 6;

struct Cue {
    std::array<Note, kMaxNotes> notes;
    std::uint8_t count;
};

inline constexpr Cue kMenuMove{{Note{0.00f, 0, 0.70f, &kMallet}}, 1};
inline constexpr Cue kConfirm{{Note{0.00f, 2, 0.70f, &kMallet}, Note{0.07f, 3, 0.80f, &kMallet}, Note{0.14f, 5, 0.90f, &kMallet}}, 3};
inline constexpr Cue kBack{{Note{0.00f, 3, 0.65f, &kMallet}, Note{0.08f, 0, 0.55f, &kMallet}}, 2};
inline constexpr Cue kTab{{Note{0.00f, 1, 0.55f, &kMallet}}, 1};
inline constexpr Cue kToggleOn{{Note{0.00f, 2, 0.60f, &kMallet}, Note{0.06f, 4, 0.70f, &kMallet}}, 2};
inline constexpr Cue kToggleOff{{Note{0.00f, 4, 0.50f, &kMallet}, Note{0.06f, 2, 0.45f, &kMallet}}, 2};
inline constexpr Cue kSliderTick{{Note{0.00f, 0, 0.60f, &kTick}}, 1};
inline constexpr Cue kError{{Note{0.00f, -2, 0.80f, &kBlock}, Note{0.10f, -2, 0.60f, &kBlock}}, 2};
inline constexpr Cue kPointScored{{Note{0.00f, 3, 0.70f, &kMallet}, Note{0.09f, 5, 0.80f, &kMallet}}, 2};
inline constexpr Cue kGamePoint{{Note{0.00f, 0, 0.70f, &kMallet}, Note{0.08f, 2, 0.75f, &kMallet}, Note{0.16f, 3, 0.80f, &kMallet}, Note{0.26f, 5, 0.95f, &kMallet}}, 4};
inline constexpr Cue kMatchPoint{{Note{0.00f, 0, 0.70f, &kMallet}, Note{0.08f, 2, 0.75f, &kMallet}, Note{0.16f, 3, 0.80f, &kMallet},
                                  Note{0.24f, 5, 0.85f, &kMallet}, Note{0.34f, 7, 0.95f, &kMallet}, Note{0.34f, 3, 0.60f, &kMallet}},
                                 6};

}
