#include <algorithm>
#include <array>
#include <cstdio>
#include <span>
#include <string_view>

#include "app/layout.hpp"
#include "app/screens.hpp"

namespace pingping::app {

namespace {

using ui::Rect;

struct TitleCard {
    ui::Card card;
    Screen opens;
};

constexpr std::array<TitleCard, 4> kTitleCards{{
    {{"Local Match", "Play a match", "01"}, Screen::LocalMatch},
    {{"Customize", "Body and outfit", "02"}, Screen::Customize},
    {{"Combos", "Every stroke", "03"}, Screen::Combos},
    {{"Credits", "Who made this", "04"}, Screen::Credits},
}};

struct ModeCard {
    ui::Card card;
    game::Lineup lineup;
    bool needs_player2;
};

constexpr std::array<ModeCard, 3> kModeCards{{
    {{"1P vs 2P", "Two players, one screen", "01"}, game::Lineup::one_vs_two(), true},
    {{"1P vs CPU", "You against the club", "02"}, game::Lineup::one_vs_cpu(), false},
    {{"CPU vs CPU", "Sit back and watch", "03"}, game::Lineup::cpu_vs_cpu(), false},
}};

constexpr std::array<unsigned, 2> kBestOf{3, 5};
constexpr std::array<std::string_view, 2> kBestOfLabels{"Best of 3", "Best of 5"};

constexpr float kLeftColumn = 452.0f;

constexpr std::array<ui::Hint, 3> kMenuHints{kMoveHint, kSelectHint, kBackHint};
constexpr std::array<ui::Hint, 2> kTitleHints{kMoveHint, kSelectHint};

int cycle(int index, int step, int count) { return (index + step + count) % count; }

float title_block(ui::DrawList& list, Rect left, std::string_view title, std::string_view subtitle) {
    const ui::Theme& theme = list.theme();
    const ui::Typography& type = list.typography();
    const float lines = static_cast<float>(1 + std::count(title.begin(), title.end(), '\n'));
    const float height = list.paragraph({left.x, left.y + 22.0f, 760.0f, lines * type.line_height(ui::TextStyle::Display)}, ui::TextStyle::Display, title, theme.ink);
    list.paragraph({left.x, left.y + 36.0f + height, 560.0f, 60.0f}, ui::TextStyle::Body, subtitle, theme.muted);
    return height;
}

void select_by_focus(App& app, std::span<const Rect> items, const ui::NavInput& in) {
    app.focus.move(items, in.move);
    app.focus.update(items.size(), app.dt, ui::kTheme.focus_time);
}

}

void enter_title(App& app) {
    if (!app.backdrop) show_backdrop(app);
}

void run_title(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    const Rect safe = list.safe_area();
    const Rect left = safe.left_slice(kLeftColumn);
    list.scrim(theme.veil.faded(0.7f));
    title_block(list, left, "The Tidy Tactical\nTable Tennis Club", "Spin, placement and a little patience.");

    const Rect grid{left.x, 268.0f, left.w, 360.0f};
    std::array<Rect, kTitleCards.size()> items;
    for (std::size_t i = 0; i < items.size(); ++i) {
        items[i] = grid.row(static_cast<int>(i / 2), 2, theme.gap).column(static_cast<int>(i % 2), 2, theme.gap);
    }
    select_by_focus(app, items, in);
    if (in.ok) push(app, kTitleCards[static_cast<std::size_t>(app.focus.current())].opens);

    for (std::size_t i = 0; i < items.size(); ++i) ui::draw(list, kTitleCards[i].card, items[i], app.focus.emphasis(static_cast<int>(i)));
    hint_bar(list, kTitleHints, left.x);
}

void run_local_match(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    const Rect safe = list.safe_area();
    list.scrim(theme.veil.faded(0.7f));
    title_block(list, safe, "Local Match", "Choose who plays.");

    std::array<const ModeCard*, kModeCards.size()> offered{};
    std::size_t count = 0;
    for (const ModeCard& mode : kModeCards) {
        if (!mode.needs_player2 || app.options.player2) offered[count++] = &mode;
    }

    constexpr int kColumns = 3;
    const Rect row{safe.x, 250.0f, safe.w, 210.0f};
    std::array<Rect, kModeCards.size() + 1> items;
    for (std::size_t i = 0; i < count; ++i) items[i] = row.column(static_cast<int>(i), kColumns, theme.gap);
    const Rect tabs{safe.x, row.bottom() + 52.0f, 330.0f, ui::kTabsHeight};
    items[count] = tabs;
    const std::size_t total = count + 1;
    const int best = app.session.best_of == kBestOf[1] ? 1 : 0;

    select_by_focus(app, std::span<const Rect>{items.data(), total}, in);
    const int current = app.focus.current();
    if (current == static_cast<int>(count) && in.horizontal() != 0) app.session.best_of = kBestOf[static_cast<std::size_t>(cycle(best, in.horizontal(), 2))];
    if (in.ok && current < static_cast<int>(count)) {
        start_match(app, offered[static_cast<std::size_t>(current)]->lineup);
        return;
    }
    if (in.back) {
        pop(app);
        return;
    }

    app.local.shown_best_of = ui::approach(app.local.shown_best_of, static_cast<float>(best), app.dt, 0.2f);
    for (std::size_t i = 0; i < count; ++i) {
        ui::Card card = offered[i]->card;
        const std::array<std::string_view, 3> tags{"01", "02", "03"};
        card.tag = tags[i];
        ui::draw(list, card, items[i], app.focus.emphasis(static_cast<int>(i)));
    }
    list.text({tabs.x, tabs.y - 16.0f}, ui::TextStyle::Label, "MATCH LENGTH", theme.muted);
    ui::draw(list, ui::Tabs{kBestOfLabels, ui::smooth(app.local.shown_best_of)}, tabs, app.focus.emphasis(static_cast<int>(count)));
    hint_bar(list, kMenuHints, safe.x);
}

namespace {

enum PauseItem : int { kResume, kCamera, kCombos, kQuit, kPauseItems };

constexpr std::array<std::string_view, kPauseItems> kPauseLabels{"Resume", "", "Combos", "Quit to title"};

constexpr std::string_view titled_camera(game::CameraStyle style) {
    constexpr std::array<std::string_view, 5> names{"Broadcast", "Behind", "Side", "Court", "Free"};
    return names[game::index_of(style)];
}

void resume(App& app) {
    app.game.resume();
    pop(app);
}

}

void enter_pause(App& app) { app.game.pause(); }

void run_pause(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    if (app.start_pressed || in.back) {
        resume(app);
        return;
    }

    constexpr float kWidth = 420.0f;
    constexpr float kGapButtons = 14.0f;
    const Rect window{640.0f - kWidth * 0.5f, 0.0f, kWidth, 372.0f};
    const Rect panel = window.offset(0.0f, 360.0f - window.h * 0.5f);

    std::array<Rect, kPauseItems> items;
    const Rect buttons = panel.inset(theme.padding).below(66.0f);
    for (int i = 0; i < kPauseItems; ++i) items[static_cast<std::size_t>(i)] = {buttons.x, buttons.y + (ui::kButtonHeight + kGapButtons) * static_cast<float>(i), buttons.w, ui::kButtonHeight};

    // Left and right change the camera while its row has focus, the shoulders from any row; up and down always walk the rows.
    const bool on_camera = app.focus.current() == kCamera;
    const int step = (on_camera ? in.horizontal() : 0) + static_cast<int>(in.next) - static_cast<int>(in.previous);
    app.focus.move(items, on_camera && in.horizontal() != 0 ? ui::Dir::None : in.move);
    if (step != 0 || (in.ok && on_camera)) {
        const int count = static_cast<int>(game::kCameraStyles.size());
        const int next = cycle(static_cast<int>(game::index_of(app.session.camera)), step != 0 ? step : 1, count);
        app.session.camera = game::kCameraStyles[static_cast<std::size_t>(next)];
        app.game.set_camera(app.session.camera);
    }
    if (in.ok) {
        switch (app.focus.current()) {
            case kResume: resume(app); return;
            case kCombos: push(app, Screen::Combos); return;
            case kQuit: go(app, Screen::Title); return;
            default: break;
        }
    }
    app.focus.update(kPauseItems, app.dt, theme.focus_time);

    // Looking at the camera options should show the match: the veil steps aside while that row has focus.
    list.scrim(theme.veil.faded(ui::lerp(0.9f, 0.12f, app.focus.emphasis(kCamera))));
    // Choosing a camera needs the match in view: the window steps aside and only the camera row stays solid.
    const float aside = app.focus.emphasis(kCamera);
    const float opacity = list.opacity();
    list.set_opacity(opacity * ui::lerp(1.0f, 0.12f, aside));
    ui::draw(list, ui::Panel{"Paused", {}}, panel);
    const std::string_view style = titled_camera(app.session.camera);
    const int written = std::snprintf(app.camera_label.data(), app.camera_label.size(), "‹   Camera · %.*s   ›", static_cast<int>(style.size()), style.data());
    for (int i = 0; i < kPauseItems; ++i) {
        const std::string_view label = i == kCamera ? std::string_view{app.camera_label.data(), static_cast<std::size_t>(written)} : kPauseLabels[static_cast<std::size_t>(i)];
        list.set_opacity(i == kCamera ? opacity : opacity * ui::lerp(1.0f, 0.12f, aside));
        ui::draw(list, ui::Button{label, i == kResume}, items[static_cast<std::size_t>(i)], app.focus.emphasis(i));
    }
    list.set_opacity(opacity);
    constexpr std::array<ui::Hint, 3> hints{{kMoveHint, kSelectHint, {"Start", "Resume"}}};
    hint_bar(list, hints, list.safe_area().x + 16.0f, true);
}

void run_finished(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    const game::Score& score = app.game.score();
    const game::Lineup& lineup = app.session.lineup;
    const game::Side winner = score.winner().value_or(game::Side::Home);

    constexpr float kWidth = 520.0f;
    const Rect panel{640.0f - kWidth * 0.5f, 170.0f, kWidth, 380.0f};
    const Rect content = panel.inset(theme.padding);
    const Rect buttons = content.bottom_slice(ui::kButtonHeight);
    const std::array<Rect, 2> items{buttons.column(0, 2, theme.gap), buttons.column(1, 2, theme.gap)};

    app.focus.move(items, in.move);
    app.focus.update(items.size(), app.dt, theme.focus_time);
    if (in.ok) {
        if (app.focus.current() == 0) start_match(app, lineup);
        else go(app, Screen::Title);
        return;
    }

    std::array<char, 40> title{};
    const std::string_view who = full_name(lineup, winner);
    const int written = std::snprintf(title.data(), title.size(), "%.*s wins", static_cast<int>(who.size()), who.data());
    std::array<char, 32> best{};
    const int best_written = std::snprintf(best.data(), best.size(), "Best of %u", score.best_of());
    std::array<char, 32> games{};
    const int games_written = std::snprintf(games.data(), games.size(), "%u – %u", score.games(game::Side::Home), score.games(game::Side::Away));
    std::array<char, 40> last{};
    const int last_written = std::snprintf(last.data(), last.size(), "Last game %u – %u", score.last_game_points(game::Side::Home), score.last_game_points(game::Side::Away));

    list.scrim(theme.veil.faded(0.85f));
    ui::draw(list, ui::Panel{{title.data(), static_cast<std::size_t>(written)}, {best.data(), static_cast<std::size_t>(best_written)}}, panel);
    const Rect score_box{content.x, content.y + 96.0f, content.w, 90.0f};
    list.label(score_box, ui::TextStyle::Display, {games.data(), static_cast<std::size_t>(games_written)}, theme.ink, ui::Align::Center);
    list.label({content.x, score_box.bottom() + 6.0f, content.w, 28.0f}, ui::TextStyle::Caption, {last.data(), static_cast<std::size_t>(last_written)}, theme.muted, ui::Align::Center);
    ui::draw(list, ui::Button{"Rematch", true}, items[0], app.focus.emphasis(0));
    ui::draw(list, ui::Button{"Menu", false}, items[1], app.focus.emphasis(1));
}

}
