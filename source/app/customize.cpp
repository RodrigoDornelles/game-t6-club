#include <array>
#include <cmath>
#include <string_view>

#include "app/layout.hpp"
#include "app/screens.hpp"

namespace pingping::app {

namespace {

using ui::Rect;

enum Item : int { kTabs, kBody, kSilhouette, kBust, kGlutes, kSkirt, kReset, kDone, kItemCount };

constexpr std::array<std::string_view, 2> kPlayers{"Player 1", "Player 2"};

struct Slide {
    std::string_view label;
    game::Trait trait;
};

// Indexed by Item - kSilhouette.
constexpr std::array<Slide, 3> kSlides{{{"Silhouette", game::Trait::Silhouette}, {"Bust", game::Trait::Bust}, {"Glutes", game::Trait::Glutes}}};

constexpr float kStep = 0.05f;
constexpr float kPanelWidth = 520.0f;
constexpr float kGlide = 0.18f;
constexpr float kRowGap = 6.0f;

game::Side side_of(int player) { return game::kSides[static_cast<std::size_t>(player)]; }

int toggled(int player, int step) { return (player + step + 2) % 2; }

float quantized(float value) { return std::round(value / kStep) * kStep; }

void show_player(App& app, int player) {
    app.customize.player = player;
    app.game.fitting_room(side_of(player));
}

void set_body(App& app, int player, bool feminine) {
    app.customize.feminine[static_cast<std::size_t>(player)] = feminine;
    app.game.match().body_preset(side_of(player), feminine ? game::Body::Feminine : game::Body::Masculine);
}

std::array<Rect, kItemCount> layout(const ui::Theme& theme, Rect panel) {
    const Rect content = panel.inset(theme.padding).below(66.0f);
    std::array<Rect, kItemCount> items;
    float y = content.y;
    const auto row = [&](float height) {
        const Rect r{content.x, y, content.w, height};
        y += height + kRowGap;
        return r;
    };
    items[kTabs] = row(ui::kTabsHeight);
    y += 8.0f;
    items[kBody] = row(ui::kRowHeight);
    for (int i = kSilhouette; i <= kGlutes; ++i) items[static_cast<std::size_t>(i)] = row(ui::kSliderHeight);
    items[kSkirt] = row(ui::kRowHeight);
    const Rect buttons = content.bottom_slice(ui::kButtonHeight);
    items[kReset] = buttons.column(0, 2, theme.gap);
    items[kDone] = buttons.column(1, 2, theme.gap);
    return items;
}

}

void enter_customize(App& app) {
    CustomizeState& state = app.customize;
    for (game::Side side : game::kSides) {
        const std::size_t i = game::index_of(side);
        const game::Appearance& look = app.game.appearance(side);
        state.feminine[i] = look.skin == game::skin_for(game::Body::Feminine);
        state.shown_feminine[i] = state.feminine[i] ? 1.0f : 0.0f;
        state.shown_skirt[i] = look.skirt ? 1.0f : 0.0f;
    }
    state.shown_player = 0.0f;
    app.backdrop = false;
    show_player(app, 0);
}

void run_customize(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    CustomizeState& state = app.customize;
    const Rect safe = list.safe_area();
    const Rect panel{safe.right() - kPanelWidth, safe.y + 8.0f, kPanelWidth, safe.h - 16.0f};
    std::array<Rect, kItemCount> items = layout(theme, panel);

    const int player = state.player;
    const game::Side side = side_of(player);
    const bool feminine = state.feminine[static_cast<std::size_t>(player)];
    // A hidden row sits on top of the one above it, which spatial navigation never picks.
    if (!feminine) items[kSkirt] = items[kGlutes];
    if (!feminine && app.focus.current() == kSkirt) app.focus.set(kGlutes);

    const int focus = app.focus.current();
    const int step = in.horizontal();
    if (in.back || (focus == kDone && in.ok)) {
        pop(app);
        return;
    }
    if (in.previous || in.next) show_player(app, toggled(player, in.next ? 1 : -1));
    if (focus == kTabs && step != 0) show_player(app, toggled(player, step));
    if (focus == kBody && (in.ok || step != 0)) set_body(app, player, !feminine);
    if (focus == kSkirt && (in.ok || step != 0)) app.game.match().set_skirt(side, !app.game.appearance(side).skirt);
    if (focus == kReset && in.ok) set_body(app, player, feminine);
    if (focus >= kSilhouette && focus <= kGlutes && step != 0) {
        const game::Trait trait = kSlides[static_cast<std::size_t>(focus - kSilhouette)].trait;
        app.game.match().set_trait_limited(side, trait, quantized(game::value_of(app.game.appearance(side).shape, trait) + kStep * static_cast<float>(step)));
    }
    // Left and right adjust every row above the buttons; only there do they walk the focus.
    app.focus.move(items, focus < kReset && step != 0 ? ui::Dir::None : in.move);
    app.focus.update(items.size(), app.dt, theme.focus_time);

    state.shown_player = ui::approach(state.shown_player, static_cast<float>(state.player), app.dt, kGlide);
    for (std::size_t i = 0; i < game::kSides.size(); ++i) {
        state.shown_feminine[i] = ui::approach(state.shown_feminine[i], state.feminine[i] ? 1.0f : 0.0f, app.dt, kGlide);
        state.shown_skirt[i] = ui::approach(state.shown_skirt[i], app.game.appearance(game::kSides[i]).skirt ? 1.0f : 0.0f, app.dt, kGlide);
    }

    const std::size_t shown = static_cast<std::size_t>(state.player);
    const game::Appearance& look = app.game.appearance(side_of(state.player));
    ui::draw(list, ui::Panel{"Customize", {}}, panel);
    ui::draw(list, ui::Tabs{kPlayers, ui::smooth(state.shown_player)}, items[kTabs], app.focus.emphasis(kTabs));
    ui::draw(list, ui::Toggle{"Body", state.shown_feminine[shown], "Feminine", "Masculine"}, items[kBody], app.focus.emphasis(kBody));
    for (int s = 0; s < static_cast<int>(kSlides.size()); ++s) {
        const Slide& slide = kSlides[static_cast<std::size_t>(s)];
        const int id = kSilhouette + s;
        ui::draw(list, ui::Slider{slide.label, game::value_of(look.shape, slide.trait), -game::kMenuTraitLimit, game::kMenuTraitLimit, 2}, items[static_cast<std::size_t>(id)],
                 app.focus.emphasis(id));
    }
    if (state.feminine[shown]) ui::draw(list, ui::Toggle{"Skirt", state.shown_skirt[shown]}, items[kSkirt], app.focus.emphasis(kSkirt));
    ui::draw(list, ui::Button{"Reset", false}, items[kReset], app.focus.emphasis(kReset));
    ui::draw(list, ui::Button{"Done", true}, items[kDone], app.focus.emphasis(kDone));

    constexpr std::array<ui::Hint, 4> hints{{kMoveHint, {"←→", "Adjust"}, {"L1 R1", "Player"}, kBackHint}};
    hint_bar(list, hints, safe.x + 16.0f, true);
}

}
