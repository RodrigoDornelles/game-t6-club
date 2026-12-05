#pragma once

#include <cstdint>

#include "game/side.hpp"

namespace pingping::game {

enum class Participant : std::uint8_t { Human, Cpu };

// Who plays each side. A human always plays from the pad of their own side: Home on port 0, Away on port 1.
struct Lineup {
    Participant home = Participant::Human;
    Participant away = Participant::Cpu;

    static constexpr Lineup one_vs_two() { return {Participant::Human, Participant::Human}; }
    static constexpr Lineup one_vs_cpu() { return {Participant::Human, Participant::Cpu}; }
    static constexpr Lineup cpu_vs_cpu() { return {Participant::Cpu, Participant::Cpu}; }

    constexpr Participant of(Side side) const { return side == Side::Home ? home : away; }
    constexpr bool human(Side side) const { return of(side) == Participant::Human; }
    constexpr bool spectating() const { return !human(Side::Home) && !human(Side::Away); }
    static constexpr std::size_t port_of(Side side) { return index_of(side); }

    friend constexpr bool operator==(const Lineup&, const Lineup&) = default;
};

}
