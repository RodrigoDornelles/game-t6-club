#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "game/match.hpp"
#include "base/result.hpp"

namespace T6::assets {

// Every key of [core.options] in the content file starts with this.
inline constexpr std::string_view kKeyPrefix = "t6club-";

// The size of the picture, in pixels; each side is within kMinSide..kMaxSide.
inline constexpr unsigned kMinSide = 320;
inline constexpr unsigned kMaxSide = 1920;

struct Resolution {
    unsigned width = 0;
    unsigned height = 0;
};

struct Manifest {
    game::Roster roster;
    // The names of the two people, as written in the content file; nothing shows them yet.
    std::array<std::string, 2> names;
    // Opens straight on a screen while developing; empty plays the normal flow. What it accepts belongs to whoever draws the screens.
    std::string debug;
    // A second human may sit down for 1P vs 2P; "disabled" hides that option from the menu.
    bool player2 = true;
    // When set it wins over the frontend's resolution option.
    std::optional<Resolution> resolution;
    // One line per key that starts with kKeyPrefix and is not known (a typo), for the caller to log.
    std::vector<std::string> warnings;
};

base::Result<Manifest> parse_manifest(std::string_view text);

}
