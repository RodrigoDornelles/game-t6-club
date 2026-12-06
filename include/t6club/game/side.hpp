#pragma once

#include <array>
#include <cstdint>

#include "t6club/base/math.hpp"

namespace T6::game {

enum class Side : std::uint8_t { Home, Away };

inline constexpr std::array<Side, 2> kSides{Side::Home, Side::Away};

constexpr Side opposite(Side side) { return side == Side::Home ? Side::Away : Side::Home; }

constexpr std::size_t index_of(Side side) { return static_cast<std::size_t>(side); }

// Home defends the -Z end of the court and looks toward +Z.
constexpr float facing_yaw(Side side) { return side == Side::Home ? 0.0f : base::kPi; }

}
