#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

#include "t6club/settings/settings.hpp"

namespace T6::app {

// The values a match is set up with, in the order they cycle, and the words that name them: shared by the setup of a local match and the
// room of a match over the network.
inline constexpr std::array<settings::MatchStyle, 3> kStyleValues{settings::MatchStyle::Realtime, settings::MatchStyle::Turn, settings::MatchStyle::Hardcore};
inline constexpr std::array<std::string_view, 3> kStyles{"Realtime", "Turn", "Hardcore"};
inline constexpr std::array<std::string_view, 3> kStyleCaptions{"Press ahead and the stroke waits for the ball", "Time slows while you choose each stroke", "No pressing ahead: time every stroke"};
inline constexpr std::string_view kTurnSoon = "Turn mode is not available yet";
inline constexpr std::array<settings::BestOf, 3> kLengthValues{settings::BestOf::Three, settings::BestOf::Five, settings::BestOf::Infinite};
inline constexpr std::array<std::string_view, 3> kLengths{"Best of 3", "Best of 5", "Infinite"};
inline constexpr std::array<std::string_view, 3> kLengthCaptions{"First to 2 games", "First to 3 games", "Until you quit"};

template <typename T, std::size_t N>
inline std::size_t index_in(const std::array<T, N>& values, T value) {
    const auto found = std::find(values.begin(), values.end(), value);
    return found == values.end() ? 0 : static_cast<std::size_t>(found - values.begin());
}

template <typename T, std::size_t N>
inline void step_through(const std::array<T, N>& values, T& value, int step) {
    value = values[(index_in(values, value) + static_cast<std::size_t>(static_cast<int>(N) + step)) % N];
}

}
