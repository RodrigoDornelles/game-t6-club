#pragma once

#include <string>
#include <string_view>

#include "game/match.hpp"
#include "base/result.hpp"

namespace pingping::assets {

struct Manifest {
    game::Roster roster;
    // Opens straight on a screen while developing; empty plays the normal flow. What it accepts belongs to whoever draws the screens.
    std::string debug;
    // A second human may sit down for 1P vs 2P; "disabled" hides that option from the menu.
    bool player2 = true;
};

base::Result<Manifest> parse_manifest(std::string_view text);

}
