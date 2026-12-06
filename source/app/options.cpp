#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string_view>

#include "t6club/app/layout.hpp"
#include "t6club/app/screens.hpp"

namespace T6::app {

namespace {

using ui::Rect;

enum Tab : int { kGraphics, kAudio, kLanguage, kTabCount };
enum class Kind : std::uint8_t { Choice, Volume };

constexpr std::array<std::string_view, kTabCount> kTabNames{"Graphics", "Audio", "Language"};

// One row: a setting with up to three named values (a Choice) or a volume from 0 to 100 (a Volume). `descriptions` may be empty: the row
// is then a single line. The Language tab has no rows of this kind: it lists the languages the game has.
struct Row {
    Tab tab;
    Kind kind;
    std::string_view label;
    std::array<std::string_view, 3> values;
    std::array<std::string_view, 3> descriptions;
    int count;
    int (*get)(const settings::Settings&);
    void (*set)(settings::Settings&, int);
};

template <typename Enum>
constexpr int as_int(Enum value) { return static_cast<int>(value); }

template <settings::Channel C>
constexpr Row volume_row(std::string_view label) {
    constexpr auto at = static_cast<std::size_t>(C);
    return {kAudio, Kind::Volume, label, {}, {}, 0, [](const settings::Settings& s) { return static_cast<int>(s.volume[at]); },
            [](settings::Settings& s, int v) { s.volume[at] = static_cast<std::uint8_t>(std::clamp(v, 0, settings::kMaxVolume)); }};
}

constexpr std::array<Row, 10> kRows{{
    {kGraphics, Kind::Choice, "Shadows", {"Off", "Low", "High"}, {"Lightest.", "A soft spot under each player.", "Real shadows. Heaviest."}, 3,
     [](const settings::Settings& s) { return as_int(s.shadows); }, [](settings::Settings& s, int v) { s.shadows = static_cast<settings::Shadows>(v); }},
    {kGraphics, Kind::Choice, "Models", {"Low", "Medium", "High"}, {}, 3, [](const settings::Settings& s) { return as_int(s.models); },
     [](settings::Settings& s, int v) { s.models = static_cast<settings::Quality>(v); }},
    {kGraphics, Kind::Choice, "Textures", {"Low", "Medium", "High"}, {}, 3, [](const settings::Settings& s) { return as_int(s.textures); },
     [](settings::Settings& s, int v) { s.textures = static_cast<settings::Quality>(v); }},
    {kGraphics, Kind::Choice, "Bounce physics", {"Off", "On", ""}, {"Rigid bodies. Lightest.", "Bust, glutes and skirt move.", ""}, 2,
     [](const settings::Settings& s) { return as_int(s.bounce); }, [](settings::Settings& s, int v) { s.bounce = static_cast<settings::Bounce>(v); }},
    {kGraphics, Kind::Choice, "Stroke names", {"Off", "On", ""}, {"", "The stroke rises over the player.", ""}, 2,
     [](const settings::Settings& s) { return as_int(s.stroke_names); }, [](settings::Settings& s, int v) { s.stroke_names = static_cast<settings::StrokeNames>(v); }},
    {kAudio, Kind::Choice, "Music", {"Classic", "Rock", ""}, {}, 2, [](const settings::Settings& s) { return as_int(s.music); },
     [](settings::Settings& s, int v) { s.music = static_cast<settings::Music>(v); }},
    volume_row<settings::Channel::Master>("Master volume"),
    volume_row<settings::Channel::Music>("Music volume"),
    volume_row<settings::Channel::Effects>("Effects volume"),
    volume_row<settings::Channel::Shoes>("Shoes volume"),
}};

constexpr float kWindowWidth = 720.0f;
constexpr float kRowGap = 8.0f;
constexpr float kVolumeStep = 5.0f;
constexpr float kNoteHeight = 26.0f;
constexpr float kTabGlide = 0.12f;
constexpr std::string_view kSoundSoon = "Music is not in yet. Your level is kept for when it is.";
constexpr std::array<ui::Hint, 3> kHints{{kMoveHint, {"←→", "Change"}, kBackHint}};

constexpr std::size_t kMaxLanguages = 8;

float height_of(const Row& row, int value) {
    if (row.kind == Kind::Volume) return ui::kRowHeight + 12.0f;
    return row.descriptions[static_cast<std::size_t>(value)].empty() ? ui::kRowHeight : ui::kChoiceHeight;
}

struct TabRows {
    std::array<const Row*, kRows.size()> rows{};
    std::size_t count = 0;
};

// The rows of a tab: the table's, or one per language on the Language tab.
std::size_t count_of(const App& app, int tab) {
    if (tab == kLanguage) return std::min(app.languages.size(), kMaxLanguages);
    std::size_t count = 0;
    for (const Row& row : kRows) count += row.tab == tab;
    return count;
}

TabRows rows_of(int tab) {
    TabRows page;
    for (const Row& row : kRows) {
        if (row.tab == tab) page.rows[page.count++] = &row;
    }
    return page;
}

void change(App& app, const Row& row, int step) {
    if (row.kind == Kind::Volume) {
        row.set(app.session.settings, row.get(app.session.settings) + step * static_cast<int>(kVolumeStep));
    } else {
        row.set(app.session.settings, (row.get(app.session.settings) + step + row.count) % row.count);
    }
    app.settings_dirty = true;
}

ui::Slider volume_slider(const Row& row, const settings::Settings& settings) {
    return {row.label, static_cast<float>(row.get(settings)), 0.0f, static_cast<float>(settings::kMaxVolume), 0, false};
}

}

void run_options(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    OptionsState& state = app.options_view;
    if (in.back) {
        pop(app);
        return;
    }
    const Rect area = window_area(list);
    const float width = std::min(kWindowWidth, area.w);
    const settings::Settings& settings = app.session.settings;

    // The window is as tall as its fullest tab so it does not jump when the tab changes.
    float tallest = 0.0f;
    for (int tab = 0; tab < kTabCount; ++tab) {
        const TabRows page = rows_of(tab);
        float total = tab == kLanguage ? static_cast<float>(count_of(app, tab)) * (ui::kRowHeight + kRowGap) : 0.0f;
        for (std::size_t i = 0; i < page.count; ++i) total += height_of(*page.rows[i], page.rows[i]->get(settings)) + kRowGap;
        tallest = std::max(tallest, total);
    }
    constexpr float kHeader = 76.0f;
    const float height = 2.0f * theme.padding + kHeader + ui::kTabsHeight + kRowGap + tallest + kNoteHeight;
    const Rect window{area.center().x - width * 0.5f, area.y + std::max(0.0f, (area.h - height) * 0.4f), width, std::min(height, area.h)};

    list.scrim(theme.veil.faded(0.8f));
    const Rect content = ui::draw(list, ui::Panel{"Options", "Kept between sessions."}, window);
    const Rect tab_bar = content.top_slice(ui::kTabsHeight);
    const ui::Tabs tabs{kTabNames, state.shown_tab};

    std::array<Rect, std::max(kRows.size(), kMaxLanguages) + 1> items;
    items[0] = tab_bar;
    // Places the rows of the tab that is open; run again when the tab changes, so what is drawn is what the tab holds.
    const auto lay_out = [&] {
        const TabRows rows = rows_of(state.tab);
        float y = tab_bar.bottom() + kRowGap + 6.0f;
        for (std::size_t i = 0; i < count_of(app, state.tab); ++i) {
            const float h = state.tab == kLanguage ? ui::kRowHeight : height_of(*rows.rows[i], rows.rows[i]->get(settings));
            items[i + 1] = {content.x, y, content.w, h};
            y += h + kRowGap;
        }
    };
    lay_out();
    const TabRows page = rows_of(state.tab);
    const int tab_before = state.tab;
    const std::size_t count = count_of(app, state.tab);
    const std::span<const Rect> spots{items.data(), count + 1};

    const int focus = app.focus.current();
    const int step = in.horizontal();
    const int tab_step = static_cast<int>(in.next) - static_cast<int>(in.previous) + (focus == 0 ? step : 0);
    int tapped_step = 0;
    int tapped_row = -1;
    for (std::size_t i = 0; in.pointer.tapped() && state.tab != kLanguage && i < page.count; ++i) {
        const Row& row = *page.rows[i];
        if (row.kind != Kind::Choice || !items[i + 1].contains(in.pointer.at)) continue;
        const int value = row.get(settings);
        const ui::ChoiceButtons buttons = ui::choice_buttons(list, ui::Choice{row.label, row.values[static_cast<std::size_t>(value)], row.descriptions[static_cast<std::size_t>(value)]}, items[i + 1]);
        tapped_step = buttons.previous.contains(in.pointer.at) ? -1 : 0;
        tapped_row = static_cast<int>(i) + 1;
    }
    int chosen = navigate(app, spots, step != 0 ? ui::Dir::None : in.move, in);
    if (tapped_step != 0 && chosen == tapped_row) {
        change(app, *page.rows[static_cast<std::size_t>(chosen - 1)], tapped_step);
        chosen = -1;
    }
    if (tab_step != 0) state.tab = (state.tab + tab_step + kTabCount) % kTabCount;
    if (chosen == 0) {
        const int tapped = in.pointer.tapped() ? ui::tab_at(list, tabs, tab_bar, in.pointer.at) : (state.tab + 1) % kTabCount;
        if (tapped >= 0) state.tab = tapped;
    }
    if (tab_step != 0 || chosen == 0) app.focus.set(std::min(app.focus.current(), static_cast<int>(count_of(app, state.tab))));
    const bool tab_changed = state.tab != tab_before;
    if (tab_changed) lay_out();

    if (!tab_changed && focus > 0 && static_cast<std::size_t>(focus) <= page.count) {
        const Row& row = *page.rows[static_cast<std::size_t>(focus - 1)];
        if (step != 0) change(app, row, step);
        if (row.kind == Kind::Volume && app.focus.grabbed() == focus && in.pointer.down) {
            const float value = ui::value_at(list, volume_slider(row, settings), items[static_cast<std::size_t>(focus)], in.pointer.at.x);
            row.set(app.session.settings, static_cast<int>(std::round(value / kVolumeStep) * kVolumeStep));
            app.settings_dirty = true;
        }
    }
    if (!tab_changed && chosen > 0) {
        if (state.tab == kLanguage) {
            const i18n::Language& language = app.languages.at(static_cast<std::size_t>(chosen - 1));
            app.languages.select(language.code);
            app.session.settings.language = language.code;
            app.book.build();
            app.settings_dirty = true;
        } else if (page.rows[static_cast<std::size_t>(chosen - 1)]->kind == Kind::Choice) {
            change(app, *page.rows[static_cast<std::size_t>(chosen - 1)], 1);
        }
    }
    state.shown_tab = ui::approach(state.shown_tab, static_cast<float>(state.tab), app.dt, kTabGlide);

    ui::draw(list, ui::Tabs{kTabNames, state.shown_tab}, tab_bar, app.focus.emphasis(0));
    const TabRows shown = rows_of(state.tab);
    const std::size_t current_language = app.languages.index_of(settings.language);
    for (std::size_t i = 0; state.tab == kLanguage && i < count_of(app, kLanguage); ++i) {
        ui::draw(list, ui::Button{app.languages.at(i).name, i == current_language}, items[i + 1], app.focus.emphasis(static_cast<int>(i) + 1));
    }
    for (std::size_t i = 0; i < shown.count; ++i) {
        const Row& row = *shown.rows[i];
        const Rect spot = items[i + 1];
        const float emphasis = app.focus.emphasis(static_cast<int>(i) + 1);
        const int value = row.get(settings);
        if (row.kind == Kind::Volume) {
            ui::draw(list, volume_slider(row, settings), spot, emphasis);
        } else {
            const auto at = static_cast<std::size_t>(value);
            ui::draw(list, ui::Choice{row.label, row.values[at], row.descriptions[at]}, spot, emphasis);
        }
    }
    if (state.tab == kAudio) list.text({content.x, content.bottom() - 4.0f}, ui::TextStyle::Caption, kSoundSoon, theme.muted);
    if (hint_bar(list, kHints, in.pointer, window.x) == kBackHint.key) pop(app);
}

void enter_language(App& app) {
    if (!app.backdrop) show_backdrop(app);
    app.focus.set(static_cast<int>(std::min(app.languages.index_of(app.session.settings.language), kMaxLanguages - 1)));
}

void run_language(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    const bool first = app.options.first_run;
    if (in.back && !first) {
        pop(app);
        return;
    }
    const std::size_t count = std::min(app.languages.size(), kMaxLanguages);
    const Rect area = window_area(list);
    constexpr float kWidth = 520.0f;
    const float width = std::min(kWidth, area.w);
    const float height = 2.0f * theme.padding + 76.0f + (ui::kButtonHeight + kRowGap) * static_cast<float>(count);
    const Rect window{area.center().x - width * 0.5f, area.center().y - height * 0.5f, width, std::min(height, area.h)};

    list.scrim(theme.veil.faded(0.8f));
    const Rect content = ui::draw(list, ui::Panel{"Language", {}}, window);
    std::array<Rect, kMaxLanguages> items;
    for (std::size_t i = 0; i < count; ++i) items[i] = {content.x, content.y + (ui::kButtonHeight + kRowGap) * static_cast<float>(i), content.w, ui::kButtonHeight};

    const int chosen = navigate(app, std::span<const Rect>{items.data(), count}, in.move, in);
    if (chosen >= 0) {
        const i18n::Language& language = app.languages.at(static_cast<std::size_t>(chosen));
        app.languages.select(language.code);
        app.session.settings.language = language.code;
        app.book.build();
        app.settings_dirty = true;
        app.options.first_run = false;
        if (first) go(app, Screen::Title);
        else pop(app);
        return;
    }
    const std::size_t current = app.languages.index_of(app.session.settings.language);
    for (std::size_t i = 0; i < count; ++i) ui::draw(list, ui::Button{app.languages.at(i).name, i == current}, items[i], app.focus.emphasis(static_cast<int>(i)));
    if (first) {
        constexpr std::array<ui::Hint, 2> hints{{kMoveHint, kSelectHint}};
        hint_bar(list, hints, in.pointer, window.x);
    } else {
        constexpr std::array<ui::Hint, 2> hints{{kSelectHint, kBackHint}};
        if (hint_bar(list, hints, in.pointer, window.x) == kBackHint.key) pop(app);
    }
}

}
