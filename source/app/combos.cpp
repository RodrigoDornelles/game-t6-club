#include "t6club/app/combos.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string_view>

#include "t6club/game/behavior/controller.hpp"
#include "t6club/i18n/catalog.hpp"

namespace T6::app {

namespace {

constexpr std::string_view kThen = " › ";

constexpr std::array<std::string_view, 5> kArrows{"", "↑", "↓", "←", "→"};
// Indexed by game::Key.
constexpr std::array<std::string_view, 3> kButtons{"A", "X", "Y"};

enum Tab : std::size_t { kRemote, kTouch, kJoystick, kExtra };

constexpr std::array<std::string_view, kComboPages> kTabs{"Remote", "Touch", "Joystick", "Extra"};
// Shown in place of a chord the scheme cannot play; the table draws a lowercase word as quiet text.
constexpr std::string_view kJoystickOnly = "joystick only";

// The joystick's stroke buttons as the probe presses them: a short press, which is all the light and block buttons need and plays the
// strong one at once.
struct StrokeButton {
    std::string_view cap;
    bool game::Pad::* field;
};
constexpr std::array<StrokeButton, 3> kStrokeButtons{{{"X", &game::Pad::light}, {"Y", &game::Pad::block}, {"B", &game::Pad::strong}}};
constexpr std::array<game::Dir, 5> kProbeDirs{game::Dir::None, game::Dir::Up, game::Dir::Down, game::Dir::Left, game::Dir::Right};
constexpr float kProbeStep = 1.0f / 60.0f;
constexpr int kProbePress = 3;
constexpr int kProbeFrames = 90;

// What the joystick does besides playing strokes: the sticks first, then its other buttons (GDD 2.1 and 2.3).
constexpr std::array<ui::KeyValue, 6> kExtras{{
    {"Where you stand", "Left\xC2\xA0stick"},
    {"Camera", "Right\xC2\xA0stick"},
    {"Camera zoom", "L2 / R2"},
    {"Jump", "L1"},
    {"Dirty stroke", "R1 + stroke"},
    {"Pause", "START"},
}};

constexpr std::array<std::string_view, 2> kTouchNotes{
    "A mouse works the same: click, hold, drag.",
    "The drag is the arrow; a stroke plays once the pointer rests.",
};

// The stroke a joystick press really plays: the button pressed briefly with the arrow (and R1) held, the ball coming.
std::size_t probe(const StrokeButton& button, game::Dir dir, bool malice) {
    game::Controller controller;
    game::Pad aim;
    aim.dir = dir;
    aim.malice = malice;
    game::Pad press = aim;
    press.*button.field = true;
    for (int i = 0; i < kProbePress; ++i) controller.update(aim, game::Window::Near, kProbeStep);
    for (int i = 0; i < kProbeFrames; ++i) {
        const game::Command command = controller.update(i < kProbePress ? press : aim, game::Window::Near, kProbeStep);
        if (command.commit) return game::move_for(command.chord);
    }
    return game::kMoveCount;
}

std::string joystick_keys(const StrokeButton& button, game::Dir dir, bool malice, const game::Move& move) {
    std::string keys;
    if (malice) keys += "R1 + ";
    if (dir != game::Dir::None) {
        keys += kArrows[static_cast<std::size_t>(dir)];
        keys += kThen;
    }
    if (move.chord.hold) keys += "hold ";
    keys += button.cap;
    return keys;
}

// For every stroke the plainest joystick press that plays it (no R1 and no arrow when it can do without), else the action button's chord.
std::array<std::string, game::kMoveCount> joystick_strokes() {
    std::array<std::string, game::kMoveCount> keys;
    for (bool malice : {false, true}) {
        for (game::Dir dir : kProbeDirs) {
            for (const StrokeButton& button : kStrokeButtons) {
                const std::size_t move = probe(button, dir, malice);
                if (move < game::kMoveCount && keys[move].empty()) keys[move] = joystick_keys(button, dir, malice, game::kMoves[move]);
            }
        }
    }
    for (std::size_t i = 0; i < keys.size(); ++i) {
        if (keys[i].empty()) keys[i] = keys_of(game::kMoves[i].chord);
    }
    return keys;
}

// The gesture for an action-button chord, as game/gesture.hpp reads a pointer: the arrow is a drag, every tap after it a tap, a hold a hold.
std::string gesture_of(const game::Chord& chord) {
    if (chord.hold) return "Hold";
    std::string keys;
    for (std::uint8_t tap = 0; tap < chord.taps; ++tap) {
        if (tap > 0) keys += kThen;
        if (tap == 0 && chord.dir != game::Dir::None) {
            keys += "Drag\xC2\xA0";
            keys += kArrows[static_cast<std::size_t>(chord.dir)];
        } else {
            keys += "Tap";
        }
    }
    return keys;
}

std::string number(const char* format, float value) {
    std::array<char, 24> buffer{};
    const int written = std::snprintf(buffer.data(), buffer.size(), format, static_cast<double>(value));
    return {buffer.data(), static_cast<std::size_t>(std::clamp(written, 0, static_cast<int>(buffer.size()) - 1))};
}

}

std::string titled(std::string_view name) {
    std::string title{name};
    title.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(title.front())));
    return title;
}

std::string keys_of(const game::Chord& chord) {
    const std::string_view button = kButtons[static_cast<std::size_t>(chord.key)];
    std::string keys;
    if (chord.dir != game::Dir::None) {
        keys += kArrows[static_cast<std::size_t>(chord.dir)];
        keys += kThen;
    }
    if (chord.hold) {
        keys += "hold ";
        keys += button;
        return keys;
    }
    for (std::uint8_t tap = 0; tap < chord.taps; ++tap) {
        if (tap > 0) keys += kThen;
        keys += button;
    }
    return keys;
}

void ComboBook::build() {
    text.clear();
    tabs = kTabs;
    pages = {};
    const auto keep = [this](std::string value) -> std::string_view { return text.emplace_back(std::move(value)); };
    const auto row = [&](std::string key, std::string value) { return ui::KeyValue{keep(std::move(key)), keep(std::move(value))}; };

    // When a chord is read and how long its parts may take, from the controller's own constants (GDD 2.2 and 2.4).
    const std::array<std::string_view, 4> timing{
        "The arrow held at the first tap picks the stroke.",
        keep(i18n::format("Taps within {0} s chain; a third plays at once.", {number("%.2f", game::kChordGap)})),
        keep(i18n::format("Held {0} s it loads, full in {1} s more; release plays it.", {number("%.2f", game::kHoldTime), number("%.1f", game::kChargeTime)})),
        "Strokes play only once the ball is coming back to you.",
    };

    ComboPage& remote = pages[kRemote];
    remote.summary = "Arrow first, then tap or hold OK.";
    for (const game::Move& move : game::kMoves) {
        remote.rows.push_back(row(titled(move.name), move.chord.key == game::Key::Action ? keys_of(move.chord) : std::string{i18n::tr(kJoystickOnly)}));
    }
    remote.notes_title = "TIMING";
    remote.notes.assign(timing.begin(), timing.begin() + 3);

    ComboPage& joystick = pages[kJoystick];
    joystick.summary = "The quickest button for every stroke.";
    const std::array<std::string, game::kMoveCount> strokes = joystick_strokes();
    for (std::size_t i = 0; i < game::kMoveCount; ++i) joystick.rows.push_back(row(titled(game::kMoves[i].name), strokes[i]));
    joystick.notes_title = "GOOD TO KNOW";
    joystick.notes.push_back("X and Y play at once; B winds up and plays on release.");

    ComboPage& extra = pages[kExtra];
    extra.summary = "What the sticks and the other buttons do.";
    extra.rows.assign(kExtras.begin(), kExtras.end());
    extra.notes_title = "GOOD TO KNOW";
    extra.notes.push_back(timing[3]);

    ComboPage& touch = pages[kTouch];
    touch.summary = "Tap, hold or drag anywhere on the screen.";
    for (const game::Move& move : game::kMoves) {
        touch.rows.push_back(row(titled(move.name), move.chord.key == game::Key::Action ? gesture_of(move.chord) : std::string{i18n::tr(kJoystickOnly)}));
    }
    touch.notes_title = "GOOD TO KNOW";
    touch.notes.assign(kTouchNotes.begin(), kTouchNotes.end());
}

}
