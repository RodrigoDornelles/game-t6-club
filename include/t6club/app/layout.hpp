#pragma once

#include <algorithm>
#include <array>
#include <span>
#include <string_view>

#include "t6club/game/lineup.hpp"
#include "t6club/ui/draw_list.hpp"
#include "t6club/ui/navigator.hpp"
#include "t6club/ui/widgets.hpp"

namespace T6::app {

// The usual keys, so every screen says the same thing the same way.
inline constexpr ui::Hint kMoveHint{"↑↓←→", "Move"};
inline constexpr ui::Hint kSelectHint{"A / B", "Select"};
inline constexpr ui::Hint kBackHint{"X / Y", "Back"};
inline constexpr ui::Hint kLookHint{"R3", "Look around"};

// The line of key hints at the foot of the safe area, left aligned with `left`; `backed` puts a white pill under it for when the scene
// is what lies behind. Hints that do not fit before `right` (the safe area's edge if not given) are dropped from the front, where the obvious ones go. Only the Back button can be pressed:
// returns its key when it was tapped this frame, or an empty view.
inline constexpr std::string_view kBackLabel = "‹  Back";

// The Back hint is a button of its own, a pill ahead of the other hints, so a finger or a pointer has something plain to press.
inline std::string_view hint_bar(ui::DrawList& list, std::span<const ui::Hint> hints, const ui::PointerInput& pointer, float left, bool backed = false,
                                 float right = 0.0f) {
    const ui::Theme& theme = list.theme();
    const ui::Rect safe = list.safe_area();
    const float y = safe.bottom() - 20.0f;
    const auto back = std::find_if(hints.begin(), hints.end(), [](const ui::Hint& hint) { return hint.key == kBackHint.key; });
    const bool has_back = back != hints.end();
    std::array<ui::Hint, 8> rest;
    std::size_t others = 0;
    for (const ui::Hint& hint : hints) {
        if (hint.key != kBackHint.key && others < rest.size()) rest[others++] = hint;
    }
    std::span<const ui::Hint> shown = has_back ? std::span<const ui::Hint>{rest.data(), others} : hints;

    constexpr float kPillHeight = 44.0f;
    constexpr float kPillGap = 20.0f;
    const float pill = has_back ? list.typography().measure(ui::TextStyle::Strong, kBackLabel) + 40.0f : 0.0f;
    const float lead = has_back ? pill + kPillGap : 0.0f;
    const float room = (right > left ? right : safe.right()) - left - (backed ? 16.0f : 0.0f) - lead;
    while (shown.size() > 1 && ui::measure(list, shown) > room) shown = shown.subspan(1);
    if (backed) list.rect({left - 16.0f, y - 22.0f, lead + ui::measure(list, shown) + 32.0f, 44.0f}, theme.hud, 22.0f);

    std::string_view tapped;
    if (has_back) {
        const ui::Rect button{left, y - kPillHeight * 0.5f, pill, kPillHeight};
        const bool over = pointer.present && button.contains(pointer.at);
        list.shadow(button, theme.shadow, 14.0f, kPillHeight * 0.5f, 4.0f);
        list.rect(button, over ? theme.accent : theme.card, kPillHeight * 0.5f);
        if (!over) list.outline(button, theme.line, 1.5f, kPillHeight * 0.5f);
        list.label(button, ui::TextStyle::Strong, kBackLabel, over ? theme.on_accent : theme.accent, ui::Align::Center);
        if (over && pointer.tapped()) tapped = kBackHint.key;
    }
    const float x = left + lead;
    ui::draw(list, shown, {x, y});
    return tapped;
}

// A column no wider than `width`, centred in the safe area: what a tall screen lays its content in.
inline ui::Rect content_column(const ui::DrawList& list, float width) {
    const ui::Rect safe = list.safe_area();
    const float w = std::min(width, safe.w);
    return {safe.center().x - w * 0.5f, safe.y, w, safe.h};
}

inline bool portrait(const ui::DrawList& list) { return list.orientation() == ui::Orientation::Portrait; }
inline bool landscape(const ui::DrawList& list) { return list.orientation() == ui::Orientation::Landscape; }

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

// A white window that fills the safe area, with room under it for the hints; a portrait screen has no width to spare for side margins.
inline ui::Rect window_area(const ui::DrawList& list) {
    const ui::Rect safe = list.safe_area();
    const float side = portrait(list) ? 0.0f : 24.0f;
    return {safe.x + side, safe.y + 4.0f, safe.w - 2.0f * side, safe.h - 60.0f};
}

}
