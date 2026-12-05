#pragma once

#include <cstdint>

namespace pingping::game {

// Topspin brushes up and forward: fast, dips, kicks forward off the table. Backspin cuts down: slow, floats, dies on the bounce.
enum class Spin : std::uint8_t { Topspin, Backspin, Sidespin };

// Cross goes to the opposite diagonal, parallel stays on the same line, inside-out opens a centred ball wide or brings a wide one in.
enum class Direction : std::uint8_t { Cross, Parallel, InsideOut };

struct Shot {
    Spin spin = Spin::Topspin;
    Direction direction = Direction::Cross;
};

}
