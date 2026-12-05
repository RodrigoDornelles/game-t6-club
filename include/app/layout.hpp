#pragma once

#include <span>

#include <string_view>

#include "game/lineup.hpp"
#include "ui/draw_list.hpp"
#include "ui/widgets.hpp"

namespace pingping::app {

// The line of key hints at the foot of the safe area, left aligned with `left`; `backed` puts a white pill under it for when the scene
// is what lies behind.
inline void hint_bar(ui::DrawList& list, std::span<const ui::Hint> hints, float left, bool backed = false) {
    const float y = list.safe_area().bottom() - 20.0f;
    if (backed) list.rect({left - 16.0f, y - 22.0f, ui::measure(list, hints) + 32.0f, 44.0f}, list.theme().hud, 22.0f);
    ui::draw(list, hints, {left, y});
}

// The usual keys, so every screen says the same thing the same way.
inline constexpr ui::Hint kMoveHint{"↑↓←→", "Move"};
inline constexpr ui::Hint kSelectHint{"OK", "Select"};
inline constexpr ui::Hint kBackHint{"Back", "Return"};

// How a side is called: short on the score pill, in full on a result.
constexpr std::string_view short_name(const game::Lineup& lineup, game::Side side) {
    const bool home = side == game::Side::Home;
    if (lineup.human(side)) return home ? "P1" : "P2";
    return lineup.spectating() ? (home ? "CPU 1" : "CPU 2") : "CPU";
}

constexpr std::string_view full_name(const game::Lineup& lineup, game::Side side) {
    const bool home = side == game::Side::Home;
    if (lineup.human(side)) return home ? "Player 1" : "Player 2";
    return lineup.spectating() ? (home ? "CPU 1" : "CPU 2") : "CPU";
}

// A white window that fills the safe area, with room under it for the hints.
inline ui::Rect window_area(const ui::DrawList& list) {
    const ui::Rect safe = list.safe_area();
    return {safe.x + 24.0f, safe.y + 4.0f, safe.w - 48.0f, safe.h - 60.0f};
}

}
