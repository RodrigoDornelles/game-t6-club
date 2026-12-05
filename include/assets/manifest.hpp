#pragma once

#include <string_view>

#include "game/match.hpp"
#include "base/result.hpp"

namespace pingping::assets {

struct Manifest {
    game::Roster roster;
};

base::Result<Manifest> parse_manifest(std::string_view text);

}
