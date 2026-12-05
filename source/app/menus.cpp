#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <span>
#include <string>
#include <string_view>

#include "app/layout.hpp"
#include "app/screens.hpp"
#include "i18n/catalog.hpp"

namespace pingping::app {

namespace {

using ui::Rect;

enum TitleItem : int { kTitleStart, kTitleCustomize, kTitleOptions, kTitleCredits, kTitleItems };

struct TitleCard {
    ui::Card card;
    Screen opens;
};

// Indexed by TitleItem. The controls are in the pause menu: they are for the match.
constexpr std::array<TitleCard, kTitleItems> kTitleCards{{
    {{"Start", "Play a match", "01"}, Screen::LocalMatch},
    {{"Customize", "Body and outfit", "02"}, Screen::Customize},
    {{"Options", "Graphics and physics", "03"}, Screen::Options},
    {{"Credits", "Who made this", "04"}, Screen::Credits},
}};
constexpr std::string_view kNotYet = "Multiplayer is not available yet";
constexpr float kNoticeLife = 2.8f;

struct ModeCard {
    ui::Card card;
    game::Lineup lineup;
    bool needs_player2;
};

// Multiplayer is shown last and greyed so the club looks like what it will be, but nothing starts it yet.
constexpr std::array<ModeCard, 4> kModeCards{{
    {{"1P vs 2P", "Two players, one screen", "01"}, game::Lineup::one_vs_two(), true},
    {{"1P vs CPU", "You against the club", "02"}, game::Lineup::one_vs_cpu(), false},
    {{"CPU vs CPU", "Sit back and watch", "03"}, game::Lineup::cpu_vs_cpu(), false},
    {{"Multiplayer", "Coming soon", "04", true}, game::Lineup::cpu_vs_cpu(), false},
}};


constexpr float kTitleGridWidth = 520.0f;
constexpr float kTitleGridHeight = 360.0f;
constexpr float kTallColumn = 760.0f;
constexpr float kHintRoom = 56.0f;
constexpr float kModeRowHeight = 210.0f;
constexpr float kModeStackHeight = 132.0f;
constexpr float kNarrow = 800.0f;

constexpr std::array<ui::Hint, 3> kMenuHints{kMoveHint, kSelectHint, kBackHint};
constexpr std::array<ui::Hint, 2> kTitleHints{kMoveHint, kSelectHint};

int cycle(int index, int step, int count) { return (index + step + count) % count; }

// The big title and its line; returns where the block ends.
float title_block(ui::DrawList& list, Rect area, std::string_view title, std::string_view subtitle) {
    const ui::Theme& theme = list.theme();
    const ui::Typography& type = list.typography();
    const float lines = static_cast<float>(1 + std::count(title.begin(), title.end(), '\n'));
    const float height = list.paragraph({area.x, area.y + 22.0f, area.w, lines * type.line_height(ui::TextStyle::Display)}, ui::TextStyle::Display, title, theme.ink);
    const float top = area.y + 36.0f + height;
    return top + list.paragraph({area.x, top, std::min(area.w, 560.0f), 60.0f}, ui::TextStyle::Body, subtitle, theme.muted);
}

void show_notice(App& app, std::string_view text) { app.notice = {text, 0.0f}; }

void draw_notice(const App& app, ui::DrawList& list) {
    if (app.notice.age < kNoticeLife) ui::draw(list, ui::Toast{app.notice.text, app.notice.age, kNoticeLife});
}

}

void enter_title(App& app) {
    if (!app.backdrop) show_backdrop(app);
}

// Landscape: the title and a 3x2 grid on the left, the match on the right. Taller screens: the title on top and a 2x3 grid at the foot,
// within thumb's reach on a phone.
void run_title(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    const Rect safe = list.safe_area();
    const bool wide = landscape(list);
    const Rect column = wide ? safe.left_slice(kTitleGridWidth) : content_column(list, kTallColumn);
    list.scrim(theme.veil.faded(0.7f));
    const float block = title_block(list, column, "The Tidy Tactical\nTable Tennis TV Club", "Spin, placement and a little patience.");

    constexpr int columns = 2;
    constexpr int rows = kTitleItems / columns;
    const float bottom = safe.bottom() - kHintRoom;
    const float cell = wide ? (kTitleGridHeight - theme.gap) / 2.0f : std::clamp((bottom - block - 40.0f - theme.gap) / 2.0f, 128.0f, 220.0f);
    const float height = cell * static_cast<float>(rows) + theme.gap * static_cast<float>(rows - 1);
    const Rect grid{column.x, bottom - height, column.w, height};
    std::array<Rect, kTitleItems> items;
    for (int i = 0; i < kTitleItems; ++i) items[static_cast<std::size_t>(i)] = grid.row(i / columns, rows, theme.gap).column(i % columns, columns, theme.gap);

    const int chosen = navigate(app, items, in.move, in);
    if (chosen >= 0) {
        push(app, kTitleCards[static_cast<std::size_t>(chosen)].opens);
        return;
    }

    for (int i = 0; i < kTitleItems; ++i) ui::draw(list, kTitleCards[static_cast<std::size_t>(i)].card, items[static_cast<std::size_t>(i)], app.focus.emphasis(i));
    hint_bar(list, kTitleHints, in.pointer, column.x);
}

void run_local_match(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    const Rect safe = list.safe_area();
    const bool stacked = safe.w < kNarrow;
    const Rect column = stacked ? content_column(list, kTallColumn) : safe;
    list.scrim(theme.veil.faded(0.7f));
    const float block = title_block(list, column, "Start", "Choose who plays.");

    std::array<const ModeCard*, kModeCards.size()> offered{};
    std::size_t count = 0;
    for (const ModeCard& mode : kModeCards) {
        if (!mode.needs_player2 || app.options.player2) offered[count++] = &mode;
    }
    const int soon = static_cast<int>(count) - 1;
    const ui::ItemMask enabled = ui::without(ui::kEveryItem, soon);

    const int kColumns = static_cast<int>(count);
    std::array<Rect, kModeCards.size()> items;
    const Rect row{column.x, std::max(block + 40.0f, safe.y + 214.0f), column.w, kModeRowHeight};
    for (std::size_t i = 0; i < count; ++i) {
        const float top = block + 40.0f + (kModeStackHeight + theme.gap) * static_cast<float>(i);
        items[i] = stacked ? Rect{column.x, top, column.w, kModeStackHeight} : row.column(static_cast<int>(i), kColumns, theme.gap);
    }

    const int chosen = navigate(app, std::span<const Rect>{items.data(), count}, in.move, in, enabled);
    if (in.pointer.tapped() && ui::hit(std::span<const Rect>{items.data(), count}, in.pointer.at) == soon) show_notice(app, kNotYet);
    if (chosen >= 0 && chosen < soon) {
        const ModeCard& mode = *offered[static_cast<std::size_t>(chosen)];
        app.setup_lineup = mode.lineup;
        app.setup_title = mode.card.title;
        push(app, Screen::Setup);
        return;
    }
    if (in.back) {
        pop(app);
        return;
    }

    for (std::size_t i = 0; i < count; ++i) {
        ui::Card card = offered[i]->card;
        const std::array<std::string_view, 4> tags{"01", "02", "03", "04"};
        card.tag = tags[i];
        ui::draw(list, card, items[i], app.focus.emphasis(static_cast<int>(i)));
    }
    if (hint_bar(list, kMenuHints, in.pointer, column.x) == kBackHint.key) pop(app);
    draw_notice(app, list);
}

namespace {

enum SetupItem : int { kShortMatch, kLongMatch, kPlay, kSetupItems };

constexpr float kSetupWidth = 560.0f;
constexpr float kSetupGap = 18.0f;
constexpr float kPickHeight = 104.0f;
constexpr float kPlayHeight = 60.0f;
constexpr float kLabelHeight = 30.0f;
constexpr std::array<std::string_view, 2> kLengths{"Best of 3", "Best of 5"};
constexpr std::array<std::string_view, 2> kLengthCaptions{"First to 2 games", "First to 3 games"};
constexpr std::array<ui::Hint, 2> kSetupHints{kMoveHint, kBackHint};

}

void enter_setup(App& app) { app.focus.set(kPlay); }

// What is left to decide once the kind of match is chosen; more rows will join the length here.
void run_setup(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    if (in.back) {
        pop(app);
        return;
    }
    const Rect area = window_area(list);
    const float width = std::min(kSetupWidth, area.w);
    const float height = 2.0f * theme.padding + 76.0f + kLabelHeight + kPickHeight + kSetupGap + kPlayHeight;
    const Rect window{area.center().x - width * 0.5f, area.center().y - height * 0.5f, width, height};

    list.scrim(theme.veil.faded(0.8f));
    const Rect content = ui::draw(list, ui::Panel{"Match setup", app.setup_title}, window);
    const Rect picks = Rect{content.x, content.y + kLabelHeight, content.w, kPickHeight};
    const std::array<Rect, kSetupItems> items{picks.column(0, 2, theme.gap * 0.6f), picks.column(1, 2, theme.gap * 0.6f),
                                              Rect{content.x, picks.bottom() + kSetupGap, content.w, kPlayHeight}};

    const int chosen = navigate(app, items, in.move, in);
    settings::BestOf& length = app.session.settings.best_of;
    if (chosen == kShortMatch || chosen == kLongMatch) {
        length = chosen == kLongMatch ? settings::BestOf::Five : settings::BestOf::Three;
        app.settings_dirty = true;
    }
    if (chosen == kPlay) {
        start_match(app, app.setup_lineup);
        return;
    }

    list.text({content.x, list.baseline_in(content.y, ui::TextStyle::Label)}, ui::TextStyle::Label, "MATCH LENGTH", theme.muted);
    for (std::size_t i = 0; i < kLengths.size(); ++i) {
        const bool selected = (length == settings::BestOf::Five) == (i == 1);
        ui::draw(list, ui::Pick{kLengths[i], kLengthCaptions[i], selected}, items[i], app.focus.emphasis(static_cast<int>(i)));
    }
    ui::draw(list, ui::Button{"Play", true}, items[kPlay], app.focus.emphasis(kPlay));
    if (hint_bar(list, kSetupHints, in.pointer, window.x) == kBackHint.key) pop(app);
}

namespace {

enum PauseItem : int { kResume, kCamera, kLook, kCombos, kOptions, kQuit, kPauseItems };

constexpr std::array<std::string_view, kPauseItems> kPauseLabels{"Resume", "", "Look around", "Controls", "Options", "Quit to title"};
constexpr float kPauseWidth = 420.0f;
constexpr float kPauseGap = 14.0f;
constexpr float kGlanceTime = 1.4f;
constexpr std::array<ui::Hint, 5> kPauseHints{{kMoveHint, kSelectHint, {"← →", "Camera"}, kLookHint, {"X / Y", "Resume"}}};

// "‹   Camera · First person   ›", from the style's own name, into the app's buffer.
std::string_view camera_label(App& app) {
    std::string style{game::name_of(app.session.camera)};
    style.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(style.front())));
    const std::string text = "‹   " + std::string{i18n::tr("Camera")} + " · " + std::string{i18n::tr(style)} + "   ›";
    std::array<char, 64>& label = app.camera_label;
    const std::size_t size = std::min(text.size(), label.size() - 1);
    std::copy_n(text.data(), size, label.data());
    label[size] = '\0';
    return {label.data(), size};
}

void resume(App& app) {
    app.game.resume();
    pop(app);
}

}

void enter_pause(App& app) {
    app.camera_glance = 0.0f;
    app.game.pause();
}

void run_pause(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    if (in.back) {
        resume(app);
        return;
    }

    const float width = std::min(kPauseWidth, list.safe_area().w);
    const float height = 66.0f + (ui::kButtonHeight + kPauseGap) * static_cast<float>(kPauseItems) - kPauseGap + 2.0f * theme.padding;
    const ui::Vec2 centre = list.screen().center();
    const Rect panel{centre.x - width * 0.5f, centre.y - height * 0.5f, width, height};

    // A drag beside the window turns the camera: the match camera is let loose for it and the chosen style comes back with the match.
    if (in.pointer.pressed) app.orbiting = !panel.contains(in.pointer.at);
    if (app.orbiting && in.pointer.dragged && app.game.camera() != game::CameraStyle::Free) {
        app.game.set_camera(game::CameraStyle::Free);
        app.look.restore_camera = true;
    }

    std::array<Rect, kPauseItems> items;
    const Rect buttons = panel.inset(theme.padding).below(66.0f);
    for (int i = 0; i < kPauseItems; ++i) items[static_cast<std::size_t>(i)] = {buttons.x, buttons.y + (ui::kButtonHeight + kPauseGap) * static_cast<float>(i), buttons.w, ui::kButtonHeight};

    // Left, right and the shoulders change the camera from any row; up and down walk the rows.
    const int step = in.horizontal() + static_cast<int>(in.next) - static_cast<int>(in.previous);
    const int chosen = navigate(app, items, step != 0 ? ui::Dir::None : in.move, in);
    if (step != 0 || chosen == kCamera) {
        app.camera_glance = 1.0f;
        const int count = static_cast<int>(game::kCameraStyles.size());
        const int tapped_step = in.pointer.tapped() && in.pointer.at.x < items[kCamera].center().x ? -1 : 1;
        const int next = cycle(static_cast<int>(game::index_of(app.session.camera)), step != 0 ? step : tapped_step, count);
        app.session.camera = game::kCameraStyles[static_cast<std::size_t>(next)];
        app.game.set_camera(app.session.camera);
    }
    switch (chosen) {
        case kResume: resume(app); return;
        case kLook: look_around(app); break;
        case kCombos: push(app, Screen::Combos); return;
        case kOptions: push(app, Screen::Options); return;
        case kQuit: go(app, Screen::Title); return;
        default: break;
    }

    // A camera change needs the match in view: for a moment after it the veil and the window step aside and only the camera row stays solid.
    app.camera_glance = std::max(0.0f, app.camera_glance - app.dt / kGlanceTime);
    const float aside = ui::smooth(std::min(1.0f, app.camera_glance * 2.0f));
    list.scrim(theme.veil.faded(ui::lerp(0.9f, 0.12f, aside)));
    const float opacity = list.opacity();
    list.set_opacity(opacity * ui::lerp(1.0f, 0.12f, aside));
    ui::draw(list, ui::Panel{"Paused", {}}, panel);
    const std::string_view camera = camera_label(app);
    for (int i = 0; i < kPauseItems; ++i) {
        const std::string_view label = i == kCamera ? camera : kPauseLabels[static_cast<std::size_t>(i)];
        list.set_opacity(i == kCamera ? opacity : opacity * ui::lerp(1.0f, 0.12f, aside));
        ui::draw(list, ui::Button{label, i == kResume}, items[static_cast<std::size_t>(i)], app.focus.emphasis(i));
    }
    list.set_opacity(opacity);
    const std::string_view tapped = hint_bar(list, kPauseHints, in.pointer, list.safe_area().x + 16.0f, true);
    if (tapped == kPauseHints.back().key) resume(app);
}

void run_finished(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    const game::Score& score = app.game.score();
    const game::Lineup& lineup = app.session.lineup;
    const game::Side winner = score.winner().value_or(game::Side::Home);

    constexpr float kWidth = 520.0f;
    constexpr float kHeight = 380.0f;
    const float width = std::min(kWidth, list.safe_area().w);
    const ui::Vec2 centre = list.screen().center();
    const Rect panel{centre.x - width * 0.5f, centre.y - kHeight * 0.5f, width, kHeight};
    const Rect content = panel.inset(theme.padding);
    const Rect buttons = content.bottom_slice(ui::kButtonHeight);
    const std::array<Rect, 2> items{buttons.column(0, 2, theme.gap), buttons.column(1, 2, theme.gap)};

    const int chosen = navigate(app, items, in.move, in);
    if (chosen >= 0) {
        if (chosen == 0) start_match(app, lineup);
        else go(app, Screen::Title);
        return;
    }

    const std::string title = i18n::format("{0} wins", {i18n::tr(full_name(lineup, winner))});
    const std::string best = i18n::format("Best of {0}", {std::to_string(score.best_of())});
    const std::string games = std::to_string(score.games(game::Side::Home)) + " – " + std::to_string(score.games(game::Side::Away));
    const std::string last = i18n::format("Last game {0} – {1}", {std::to_string(score.last_game_points(game::Side::Home)), std::to_string(score.last_game_points(game::Side::Away))});

    list.scrim(theme.veil.faded(0.85f));
    ui::draw(list, ui::Panel{title, best}, panel);
    const Rect score_box{content.x, content.y + 96.0f, content.w, 90.0f};
    list.label(score_box, ui::TextStyle::Display, games, theme.ink, ui::Align::Center);
    list.label({content.x, score_box.bottom() + 6.0f, content.w, 28.0f}, ui::TextStyle::Caption, last, theme.muted, ui::Align::Center);
    ui::draw(list, ui::Button{"Rematch", true}, items[0], app.focus.emphasis(0));
    ui::draw(list, ui::Button{"Menu", false}, items[1], app.focus.emphasis(1));
}

}
