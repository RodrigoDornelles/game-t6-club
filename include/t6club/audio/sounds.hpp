#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "t6club/audio/impact.hpp"
#include "t6club/audio/ui_tones.hpp"

namespace T6::audio {

// Same order as the settings sliders; Master is applied last and is not a bus.
enum class Channel : std::uint8_t { Master, Music, Effects, Shoes };

inline constexpr std::size_t kChannelCount = 4;

enum class Sound : std::uint8_t {
    TableBounce, PaddlePush, PaddleSmash, PaddleFrame, NetCord, FloorBounce,
    Squeak, Plant, Step,
    MenuMove, Confirm, Back, Tab, ToggleOn, ToggleOff, SliderTick, Error, PointScored, GamePoint, MatchPoint,
};

inline constexpr std::size_t kSoundCount = static_cast<std::size_t>(Sound::MatchPoint) + 1;

enum class Kind : std::uint8_t { Impact, Cue, Squeak, Plant };

struct SoundDef {
    Kind kind;
    Channel bus;
    const ImpactSpec* impact = nullptr;
    const Cue* cue = nullptr;
};

// Indexed by Sound. Menu cues go on the Effects bus.
inline constexpr std::array<SoundDef, kSoundCount> kSoundDefs{
    SoundDef{Kind::Impact, Channel::Effects, &kTableBounce},
    SoundDef{Kind::Impact, Channel::Effects, &kPaddlePush},
    SoundDef{Kind::Impact, Channel::Effects, &kPaddleSmash},
    SoundDef{Kind::Impact, Channel::Effects, &kPaddleFrame},
    SoundDef{Kind::Impact, Channel::Effects, &kNetCord},
    SoundDef{Kind::Impact, Channel::Effects, &kFloorBounce},
    SoundDef{Kind::Squeak, Channel::Shoes},
    SoundDef{Kind::Plant, Channel::Shoes, &kStepSpec},
    SoundDef{Kind::Impact, Channel::Shoes, &kStepSpec},
    SoundDef{Kind::Cue, Channel::Effects, nullptr, &kMenuMove},
    SoundDef{Kind::Cue, Channel::Effects, nullptr, &kConfirm},
    SoundDef{Kind::Cue, Channel::Effects, nullptr, &kBack},
    SoundDef{Kind::Cue, Channel::Effects, nullptr, &kTab},
    SoundDef{Kind::Cue, Channel::Effects, nullptr, &kToggleOn},
    SoundDef{Kind::Cue, Channel::Effects, nullptr, &kToggleOff},
    SoundDef{Kind::Cue, Channel::Effects, nullptr, &kSliderTick},
    SoundDef{Kind::Cue, Channel::Effects, nullptr, &kError},
    SoundDef{Kind::Cue, Channel::Effects, nullptr, &kPointScored},
    SoundDef{Kind::Cue, Channel::Effects, nullptr, &kGamePoint},
    SoundDef{Kind::Cue, Channel::Effects, nullptr, &kMatchPoint},
};

}
