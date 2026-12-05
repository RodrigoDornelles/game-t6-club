#include "app/combos.hpp"

#include <array>
#include <cctype>
#include <string_view>

namespace pingping::app {

namespace {

constexpr std::string_view kNoBreakSpace = "\xC2\xA0";

constexpr std::array<std::string_view, 5> kArrows{"", "↑", "↓", "←", "→"};
constexpr std::array<std::string_view, 3> kButtons{"A", "X", "Y"};

// What the joystick has besides the strokes that kMoves gives another button (GDD 2.3), in the order the tab reads: the strong button, the
// light button and its strokes, the block button and its strokes, then the rest. 
constexpr std::array<ui::KeyValue, 9> kJoystickOnly{{
    {"Power, wind up", "B"},
    {"Curl", "B + ← / →"},
    {"Rocket", "B + ↑"},
    {"Light, quick", "X"},
    {"Block, quick", "Y"},
    {"Dirty stroke", "R1 + A / X / Y"},
    {"Jump", "L1"},
    {"Where to stand", "Left\xC2\xA0stick"},
    {"Camera", "Right\xC2\xA0stick / L2 / R2"},
}};
constexpr std::size_t kStrongRows = 3;

bool joystick_stroke(const game::Move& move) { return move.chord.key != game::Key::Action; }

// A joystick stroke has no arrow of its own to show for the block button; the malice button makes any of them the dirty one.
std::string joystick_keys(const game::Move& move) {
    if (move.chord.key == game::Key::Block) return game::dirty(move) ? "R1 + Y" : "Y";
    return keys_of(move.chord);
}

std::string titled(std::string_view name) {
    std::string title{name};
    title.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(title.front())));
    return title;
}

}

std::string keys_of(const game::Chord& chord) {
    const std::string_view button = kButtons[static_cast<std::size_t>(chord.key)];
    std::string keys;
    if (chord.hold) {
        keys += "Hold";
        keys += kNoBreakSpace;
        keys += button;
    } else {
        for (std::uint8_t tap = 0; tap < chord.taps; ++tap) {
            if (tap > 0) keys += ' ';
            keys += button;
        }
    }
    if (chord.dir != game::Dir::None) {
        keys += " + ";
        keys += kArrows[static_cast<std::size_t>(chord.dir)];
    }
    return keys;
}

ComboBook::ComboBook() {
    const auto add = [this](std::string name, std::string keys) {
        text.push_back(std::move(name));
        text.push_back(std::move(keys));
        return ui::KeyValue{text[text.size() - 2], text.back()};
    };
    const auto strokes_of = [&](game::Key key) {
        for (const game::Move& move : game::kMoves) {
            if (move.chord.key == key) joystick.push_back(add(titled(move.name), joystick_keys(move)));
        }
    };
    for (const game::Move& move : game::kMoves) {
        if (!joystick_stroke(move)) remote.push_back(add(titled(move.name), keys_of(move.chord)));
    }

    const auto only = [this](std::size_t from, std::size_t to) { joystick.insert(joystick.end(), kJoystickOnly.begin() + static_cast<std::ptrdiff_t>(from), kJoystickOnly.begin() + static_cast<std::ptrdiff_t>(to)); };
    only(0, kStrongRows + 1);
    strokes_of(game::Key::Light);
    only(kStrongRows + 1, kStrongRows + 2);
    strokes_of(game::Key::Block);
    only(kStrongRows + 2, kJoystickOnly.size());
}

}
