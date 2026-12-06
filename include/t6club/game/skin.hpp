#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "t6club/game/body.hpp"

namespace T6::game {

enum class Skin : std::uint8_t { SkaterMasculine, TankFeminine };

inline constexpr std::array<Skin, 2> kSkins{Skin::SkaterMasculine, Skin::TankFeminine};

constexpr std::size_t index_of(Skin skin) { return static_cast<std::size_t>(skin); }

constexpr Skin skin_for(Body body) { return body == Body::Feminine ? Skin::TankFeminine : Skin::SkaterMasculine; }

constexpr Skin next(Skin skin) { return kSkins[(index_of(skin) + 1) % kSkins.size()]; }

constexpr std::string_view name_of(Skin skin) {
    constexpr std::array<std::string_view, 2> names{"skater-masculine", "tank-feminine"};
    return names[index_of(skin)];
}

constexpr std::optional<Skin> skin_named(std::string_view name) {
    for (Skin skin : kSkins) {
        if (name_of(skin) == name) return skin;
    }
    return std::nullopt;
}

}
