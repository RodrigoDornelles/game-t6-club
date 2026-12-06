#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace T6::app {

// A room as the libretro lobby lists it, with only what a core needs to find and join it.
struct LobbyRoom {
    std::string username;
    std::string core_name;
    std::string core_version;
    std::string host;
    std::string mitm_session;
    unsigned port = 0;
    unsigned players = 0;
    bool password = false;
    bool connectable = true;
};

// The lobby's /list: a JSON array of {"fields": {...}}. Anything that is not that gives an empty list; fields that are not plain values
// (strings, numbers, booleans) are skipped.
std::vector<LobbyRoom> parse_lobby(std::string_view json);

}
