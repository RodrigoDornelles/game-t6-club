#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>

#include "t6club/app/layout.hpp"
#include "t6club/app/screens.hpp"

namespace T6::app {

namespace {

using ui::Rect;

enum Item : int { kLook, kTabs, kSection, kBody, kSilhouette, kBust, kGlutes, kSkirt, kNumber, kClothes, kRotate, kReset, kDone, kItemCount };
enum Section : int { kBodySection, kOutfitSection };

constexpr std::array<std::string_view, 2> kPlayers{"Player 1", "Player 2"};
constexpr std::array<std::string_view, 2> kSections{"Body", "Outfit"};

struct Slide {
    std::string_view label;
    game::Trait trait;
};

// Indexed by Item - kSilhouette, in the order of game::kMenuTraits.
constexpr std::array<Slide, 3> kSlides{{{"Silhouette", game::Trait::Silhouette}, {"Bust", game::Trait::Bust}, {"Glutes", game::Trait::Glutes}}};

game::Body body_of(bool feminine) { return feminine ? game::Body::Feminine : game::Body::Masculine; }

// A slider whose trait has no declared range for the body (the content file's [limits]) stays at 0, greyed, and focus skips it like the
// pointer does; so does the skirt row for the masculine body.
// The clothes are not made yet: that row is always greyed.
// Outfit: the bottom is a choice for the feminine body only (the masculine one wears shorts); the number is for both.
ui::ItemMask items_of(int section, bool feminine, const game::Limits& limits) {
    ui::ItemMask mask = ui::without(ui::kEveryItem, kClothes);
    if (section == kBodySection) {
        mask = ui::without(ui::without(mask, kSkirt), kNumber);
    } else {
        for (int item : {kBody, kSilhouette, kBust, kGlutes}) mask = ui::without(mask, item);
    }
    if (!feminine) mask = ui::without(mask, kSkirt);
    for (int s = 0; s < static_cast<int>(kSlides.size()); ++s) {
        if (!limits.of(body_of(feminine), kSlides[static_cast<std::size_t>(s)].trait).declared) mask = ui::without(mask, kSilhouette + s);
    }
    return mask;
}

constexpr float kStep = 0.05f;
constexpr float kPanelWidth = 520.0f;
constexpr float kGlide = 0.18f;
constexpr float kRowGap = 4.0f;
constexpr float kHeader = 56.0f;
constexpr float kSlider = 70.0f;
constexpr float kRotateRow = 48.0f;
constexpr float kButtonsGap = 12.0f;
constexpr float kLookWidth = 168.0f;
constexpr float kLookHeight = 40.0f;
constexpr float kSheetHints = 60.0f;

// Dropped from the front when the room runs out: how to turn the character on each device is kept the longest, after Back.
constexpr std::array<ui::Hint, 7> kHints{{kMoveHint, {"←→", "Adjust"}, {"L1 R1", "Player"}, kLookHint, {"L2 R2", "Rotate"}, {"Drag", "Rotate"}, kBackHint}};

game::Side side_of(int player) { return game::kSides[static_cast<std::size_t>(player)]; }

int toggled(int player, int step) { return (player + step + 2) % 2; }

float quantized(float value) { return std::round(value / kStep) * kStep; }

void show_player(App& app, int player) {
    app.customize.player = player;
    app.game.fitting_room(side_of(player));
}

void set_body(App& app, int player, bool feminine) {
    app.customize.feminine[static_cast<std::size_t>(player)] = feminine;
    game::Match& match = app.game.match();
    match.body_preset(side_of(player), body_of(feminine));
    match.fit_to_menu(side_of(player), body_of(feminine));
}

void set_trait(App& app, game::Side side, bool feminine, game::Trait trait, float value) {
    app.game.match().set_trait_in_band(side, body_of(feminine), trait, quantized(value));
}

// Everything the panel holds, top to bottom (the skirt row included); the same in the side panel and in the bottom sheet.
float panel_height(const ui::Theme& theme) {
    return 2.0f * theme.padding + kHeader + 2.0f * ui::kTabsHeight + ui::kRowHeight + 3.0f * kSlider + kRotateRow + 7.0f * kRowGap + kButtonsGap +
           ui::kButtonHeight;
}

// Landscape and square: a panel on the right, the character on the left. Portrait: a bottom sheet over the hints, the character above it.
Rect panel_area(const ui::DrawList& list) {
    const Rect safe = list.safe_area();
    if (portrait(list)) {
        const float height = panel_height(list.theme());
        return {safe.x, safe.bottom() - kSheetHints - height, safe.w, height};
    }
    const float width = std::min(kPanelWidth, safe.w * 0.56f);
    return {safe.right() - width, safe.y + 8.0f, width, safe.h - 16.0f};
}

// The rows of the section shown start under the tabs; Rotate stays where it is whichever section is open.
std::array<Rect, kItemCount> layout(const ui::Theme& theme, Rect panel, int section) {
    const Rect content = panel.inset(theme.padding);
    std::array<Rect, kItemCount> items;
    items[kLook] = {content.right() - kLookWidth, content.y - 4.0f, kLookWidth, kLookHeight};
    float y = content.y + kHeader;
    const auto row = [&](float height) {
        const Rect r{content.x, y, content.w, height};
        y += height + kRowGap;
        return r;
    };
    items[kTabs] = row(ui::kTabsHeight);
    items[kSection] = row(ui::kTabsHeight);
    const float rows_top = y;
    const Rect nothing{content.x, rows_top, content.w, 0.0f};
    items[kBody] = items[kSilhouette] = items[kBust] = items[kGlutes] = items[kSkirt] = items[kNumber] = items[kClothes] = nothing;
    if (section == kBodySection) {
        items[kBody] = row(ui::kRowHeight);
        for (int i = kSilhouette; i <= kGlutes; ++i) items[static_cast<std::size_t>(i)] = row(kSlider);
    } else {
        items[kSkirt] = row(ui::kRowHeight);
        items[kNumber] = row(ui::kRowHeight);
        items[kClothes] = row(ui::kRowHeight);
    }
    y = rows_top + ui::kRowHeight + 3.0f * (kSlider + kRowGap) + kRowGap;
    items[kRotate] = row(kRotateRow);
    const Rect buttons = content.bottom_slice(ui::kButtonHeight);
    items[kReset] = buttons.column(0, 2, theme.gap);
    items[kDone] = buttons.column(1, 2, theme.gap);
    return items;
}

std::string_view number_text(std::array<char, 8>& buffer, int number) {
    if (number == game::kNoNumber) return "None";
    const int written = std::snprintf(buffer.data(), buffer.size(), "%d", number);
    return {buffer.data(), static_cast<std::size_t>(std::max(0, std::min(written, static_cast<int>(buffer.size()) - 1)))};
}

ui::Slider slider_for(const game::Appearance& look, const Slide& slide, const game::Range& range) {
    if (!range.declared) return {slide.label, 0.0f, 0.0f, 1.0f, 2, false, true};
    return {slide.label, game::value_of(look.shape, slide.trait), range.low, range.high, 2, true};
}

}

void enter_customize(App& app) {
    CustomizeState& state = app.customize;
    for (game::Side side : game::kSides) {
        const std::size_t i = game::index_of(side);
        const game::Appearance& look = app.game.appearance(side);
        state.feminine[i] = look.skin == game::skin_for(game::Body::Feminine);
        app.game.match().fit_to_menu(side, body_of(state.feminine[i]));
        state.shown_feminine[i] = state.feminine[i] ? 1.0f : 0.0f;
        state.shown_skirt[i] = look.skirt ? 1.0f : 0.0f;
    }
    state.shown_player = 0.0f;
    state.section = state.shown_section = kBodySection;
    app.backdrop = false;
    show_player(app, 0);
    if (app.focus.current() == kLook) app.focus.set(kTabs);
}

void run_customize(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    CustomizeState& state = app.customize;
    const Rect panel = panel_area(list);
    const int player = state.player;
    const game::Side side = side_of(player);
    const bool feminine = state.feminine[static_cast<std::size_t>(player)];
    const std::array<Rect, kItemCount> items = layout(theme, panel, state.section);
    if (in.pointer.pressed) app.orbiting = !panel.contains(in.pointer.at);
    const ui::ItemMask enabled = items_of(state.section, feminine, app.game.match().limits());
    const game::Appearance& before = app.game.appearance(side);
    const ui::Tabs tabs{kPlayers, ui::smooth(state.shown_player)};

    const int focus = ui::enabled(enabled, app.focus.current()) ? app.focus.current() : kBody;
    app.focus.set(focus);
    const int step = in.horizontal();
    const bool adjusts = focus >= kTabs && focus < kReset;
    // Left and right adjust every row of the panel; only on the buttons do they walk the focus.
    const int chosen = navigate(app, items, adjusts && step != 0 ? ui::Dir::None : in.move, in, enabled);
    if (in.back || chosen == kDone) {
        pop(app);
        return;
    }
    if (chosen == kLook) look_around(app);
    if (in.previous || in.next) show_player(app, toggled(player, in.next ? 1 : -1));
    if (focus == kTabs && step != 0) show_player(app, toggled(player, step));
    if (chosen == kTabs) {
        const int tab = in.pointer.tapped() ? ui::tab_at(list, tabs, items[kTabs], in.pointer.at) : toggled(player, 1);
        if (tab >= 0 && tab != player) show_player(app, tab);
    }
    if (focus == kSection && step != 0) state.section = toggled(state.section, step);
    if (chosen == kSection) {
        const int tab = in.pointer.tapped() ? ui::tab_at(list, ui::Tabs{kSections, ui::smooth(state.shown_section)}, items[kSection], in.pointer.at) : toggled(state.section, 1);
        if (tab >= 0) state.section = tab;
    }
    const int grabbed = app.focus.grabbed();
    const bool dragging = in.pointer.down && in.pointer.dragged;
    if (chosen == kBody || (focus == kBody && step != 0) || (grabbed == kBody && dragging && ui::on_at(items[kBody], in.pointer.at.x) != feminine)) {
        set_body(app, player, !feminine);
    }
    if (chosen == kSkirt || (focus == kSkirt && step != 0)) app.game.match().set_skirt(side, !before.skirt);
    if (grabbed == kSkirt && dragging) app.game.match().set_skirt(side, ui::on_at(items[kSkirt], in.pointer.at.x));
    if (chosen == kNumber || (focus == kNumber && step != 0)) {
        const int next = before.number + (chosen == kNumber ? 1 : step);
        app.game.match().set_number(side, next > game::kMaxNumber ? game::kNoNumber : next < game::kNoNumber ? game::kMaxNumber : next);
    }
    if (chosen == kReset) set_body(app, player, feminine);
    for (int s = 0; s < static_cast<int>(kSlides.size()); ++s) {
        const int id = kSilhouette + s;
        const game::Trait trait = kSlides[static_cast<std::size_t>(s)].trait;
        if (!ui::enabled(enabled, id)) continue;
        if (focus == id && step != 0) set_trait(app, side, feminine, trait, game::value_of(before.shape, trait) + kStep * static_cast<float>(step));
        if (grabbed == id && in.pointer.down) {
            set_trait(app, side, feminine, trait, ui::value_at(list, slider_for(before, kSlides[static_cast<std::size_t>(s)], app.game.match().limits().of(body_of(feminine), trait)), items[static_cast<std::size_t>(id)], in.pointer.at.x));
        }
    }

    const ui::TurnButtons turn = ui::turn_buttons(items[kRotate]);
    state.pointer_spin = !in.pointer.down ? 0 : turn.left.contains(in.pointer.at) ? -1 : turn.right.contains(in.pointer.at) ? 1 : 0;
    state.rotating = app.focus.current() == kRotate;
    state.shown_player = ui::approach(state.shown_player, static_cast<float>(state.player), app.dt, kGlide);
    state.shown_section = ui::approach(state.shown_section, static_cast<float>(state.section), app.dt, kGlide);
    for (std::size_t i = 0; i < game::kSides.size(); ++i) {
        state.shown_feminine[i] = ui::approach(state.shown_feminine[i], state.feminine[i] ? 1.0f : 0.0f, app.dt, kGlide);
        state.shown_skirt[i] = ui::approach(state.shown_skirt[i], app.game.appearance(game::kSides[i]).skirt ? 1.0f : 0.0f, app.dt, kGlide);
    }

    const std::size_t shown = static_cast<std::size_t>(state.player);
    const bool shown_feminine = state.feminine[shown];
    const game::Appearance& look = app.game.appearance(side_of(state.player));
    const std::array<Rect, kItemCount> shown_items = layout(theme, panel, state.section);
    ui::draw(list, ui::Panel{"Customize", {}}, panel);
    ui::draw(list, ui::Button{"Look around"}, shown_items[kLook], app.focus.emphasis(kLook));
    ui::draw(list, ui::Tabs{kPlayers, ui::smooth(state.shown_player)}, shown_items[kTabs], app.focus.emphasis(kTabs));
    ui::draw(list, ui::Tabs{kSections, ui::smooth(state.shown_section)}, shown_items[kSection], app.focus.emphasis(kSection));
    if (state.section == kBodySection) {
        ui::draw(list, ui::Toggle{"Body", state.shown_feminine[shown], "Feminine", "Masculine"}, shown_items[kBody], app.focus.emphasis(kBody));
        for (int s = 0; s < static_cast<int>(kSlides.size()); ++s) {
            const int id = kSilhouette + s;
            ui::draw(list, slider_for(look, kSlides[static_cast<std::size_t>(s)], app.game.match().limits().of(body_of(shown_feminine), kSlides[static_cast<std::size_t>(s)].trait)), shown_items[static_cast<std::size_t>(id)], app.focus.emphasis(id));
        }
    } else {
        if (shown_feminine) ui::draw(list, ui::Toggle{"Bottom", state.shown_skirt[shown], "Skirt", "Shorts"}, shown_items[kSkirt], app.focus.emphasis(kSkirt));
        else ui::draw(list, ui::Choice{"Bottom", "Shorts", {}}, shown_items[kSkirt], 0.0f);
        ui::draw(list, ui::Choice{"Number", number_text(state.number_label, look.number), {}}, shown_items[kNumber], app.focus.emphasis(kNumber));
        const float opacity = list.opacity();
        list.set_opacity(opacity * 0.45f);
        ui::draw(list, ui::Choice{"Clothes", "Coming soon", {}}, shown_items[kClothes], 0.0f);
        list.set_opacity(opacity);
    }
    ui::draw(list, ui::Turn{"Rotate", state.spin < -0.05f, state.spin > 0.05f}, shown_items[kRotate], app.focus.emphasis(kRotate));
    ui::draw(list, ui::Button{"Reset", false}, shown_items[kReset], app.focus.emphasis(kReset));
    ui::draw(list, ui::Button{"Done", true}, shown_items[kDone], app.focus.emphasis(kDone));

    const float hints_end = portrait(list) ? 0.0f : panel.x - theme.gap;
    const std::string_view tapped = hint_bar(list, kHints, in.pointer, list.safe_area().x + 16.0f, true, hints_end);
    if (tapped == kBackHint.key) pop(app);
}

}
