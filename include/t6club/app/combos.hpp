#pragma once

#include <array>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

#include "t6club/game/moves.hpp"
#include "t6club/ui/widgets.hpp"

namespace T6::app {

// One tab of the controls window: what it is about, its rows and the notes under them.
struct ComboPage {
    std::string_view summary;
    std::vector<ui::KeyValue> rows;
    std::string_view notes_title;
    std::vector<std::string_view> notes;
};

inline constexpr std::size_t kComboPages = 4;

// The tabs of the controls window: the remote's chords and the joystick's strokes written from game::kMoves (the joystick ones found by
// pressing each button through a game::Controller, so the table cannot drift from how a press is really read), the joystick's other
// buttons and the timing rules from the controller's constants, and the touch gestures. The strings live here and the rows are views into
// them, so a built book must stay where it is.
struct ComboBook {
    std::deque<std::string> text;
    std::array<std::string_view, kComboPages> tabs;
    std::array<ComboPage, kComboPages> pages;

    ComboBook() = default;
    ComboBook(const ComboBook&) = delete;
    ComboBook& operator=(const ComboBook&) = delete;

    // (Re)writes every page, in the language that is active: the notes with numbers in them are built from translated sentences.
    void build();
};

// A move's name for a label: "angle left" becomes "Angle left".
std::string titled(std::string_view name);

// Key caps for a chord in the order it is played, the arrow first: "↓ › A › A", "↑ › A", "hold A".
std::string keys_of(const game::Chord& chord);

}
