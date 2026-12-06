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
    std::string country;
    unsigned host_method = 0;
    std::string relay_host;
    unsigned port = 0;
    unsigned relay_port = 0;
    unsigned players = 0;
    bool password = false;
    bool connectable = true;

    // Through a relay: the address to dial is the relay's, with the session.
    bool relayed() const { return !mitm_session.empty() && host_method == 3; }
};

// Where a room is played from, in capitals: the region of its relay by its address (SAO PAULO, NEW YORK, MADRID, SINGAPORE, else the relay's
// first name), or the host's country, or WEB for a room that has neither (the browser's, which the lobby cannot place).
std::string server_of(const LobbyRoom& room);

// The lobby's /list: a JSON array of {"fields": {...}}. Anything that is not that gives an empty list; fields that are not plain values
// (strings, numbers, booleans) are skipped.
std::vector<LobbyRoom> parse_lobby(std::string_view json);

}
