#pragma once

#include <deque>
#include <string>
#include <vector>

#include "game/moves.hpp"
#include "ui/widgets.hpp"

namespace pingping::app {

// The two tabs of the combos window, written from game::kMoves so a new stroke shows up by itself. The strings live here and the rows
// are views into them, so a built book must stay where it is.
struct ComboBook {
    std::deque<std::string> text;
    std::vector<ui::KeyValue> remote;
    std::vector<ui::KeyValue> joystick;

    ComboBook();
    ComboBook(const ComboBook&) = delete;
    ComboBook& operator=(const ComboBook&) = delete;
};

// Key caps for a chord, as the table draws them: "A + ←", "A A", "Hold A".
std::string keys_of(const game::Chord& chord);

}
