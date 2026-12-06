#include <algorithm>
#include <array>
#include <span>
#include <string_view>

#include "t6club/app/layout.hpp"
#include "t6club/app/screens.hpp"
#include "t6club/assets/files.hpp"
#include "t6club/assets/layout.hpp"

namespace T6::app {

namespace {

using ui::Rect;

constexpr float kColumnGap = 56.0f;
constexpr int kMaxColumns = 3;
constexpr float kNarrowestColumn = 320.0f;
constexpr float kNotesTitle = 26.0f;
constexpr float kTabGlide = 0.12f;
constexpr float kScrollStep = 84.0f;
constexpr float kScrollEase = 14.0f;
constexpr float kSectionGap = 26.0f;
constexpr float kCreditsWidth = 780.0f;
constexpr int kFadeBands = 6;
constexpr float kFadeBand = 4.0f;
constexpr std::string_view kMissingCredits = "Credits\ncredits.txt was not found next to the content file.";

float notes_height(const ui::DrawList& list, const ComboPage& page, float width) {
    if (page.notes.empty()) return 0.0f;
    float height = kNotesTitle;
    for (std::string_view note : page.notes) height += list.typography().wrapped_height(ui::TextStyle::Caption, note, width);
    return height;
}

float measure_section(const ui::DrawList& list, const CreditSection& section, float width) {
    const ui::Typography& type = list.typography();
    const float body = section.body.empty() ? 0.0f : 6.0f + type.wrapped_height(ui::TextStyle::Body, section.body, width);
    return type.line_height(ui::TextStyle::Heading) + body + kSectionGap;
}

}

void enter_combos(App& app) { app.combo_tab = {}; }

void run_combos(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    ComboState& state = app.combo_tab;
    if (in.back) {
        pop(app);
        return;
    }
    const int pages = static_cast<int>(kComboPages);
    const Rect window = window_area(list);
    const ComboPage& shown = app.book.pages[static_cast<std::size_t>(state.tab)];
    list.scrim(theme.veil.faded(0.8f));
    const Rect content = ui::draw(list, ui::Panel{"Controls", shown.summary}, window);
    const Rect tab_bar = content.top_slice(ui::kTabsHeight);
    const ui::Tabs tabs{app.book.tabs, state.shown_tab};

    const std::array<Rect, 1> items{tab_bar};
    const int step = in.horizontal() + static_cast<int>(in.next) - static_cast<int>(in.previous);
    const int tapped = navigate(app, items, ui::Dir::None, in) == 0 && in.pointer.tapped() ? ui::tab_at(list, tabs, tab_bar, in.pointer.at) : -1;
    if (step != 0) state.tab = (state.tab + step + pages) % pages;
    if (tapped >= 0) state.tab = tapped;
    state.shown_tab = ui::approach(state.shown_tab, static_cast<float>(state.tab), app.dt, kTabGlide);
    ui::draw(list, ui::Tabs{app.book.tabs, state.shown_tab}, tab_bar, app.focus.emphasis(0));

    const ComboPage& page = app.book.pages[static_cast<std::size_t>(state.tab)];
    const Rect body = content.below(ui::kTabsHeight + 10.0f);
    const float notes = notes_height(list, page, body.w);
    // Columns are added until the rows fit above the notes, so every tab can list every stroke in the same order.
    const float room = body.h - notes - 8.0f;
    int columns = 1;
    while (columns < kMaxColumns && body.w / static_cast<float>(columns + 1) >= kNarrowestColumn &&
           static_cast<float>((page.rows.size() + static_cast<std::size_t>(columns) - 1) / static_cast<std::size_t>(columns)) * ui::kTableRowHeight > room) {
        ++columns;
    }
    const std::size_t per_column = (page.rows.size() + static_cast<std::size_t>(columns) - 1) / static_cast<std::size_t>(columns);
    const std::span<const ui::KeyValue> rows{page.rows};
    for (int c = 0; c < columns; ++c) {
        const std::size_t first = std::min(rows.size(), per_column * static_cast<std::size_t>(c));
        ui::draw(list, ui::Table{rows.subspan(first, std::min(per_column, rows.size() - first))}, body.column(c, columns, kColumnGap));
    }

    if (notes > 0.0f) {
        const Rect area = body.bottom_slice(notes);
        list.text({area.x, area.y + 14.0f}, ui::TextStyle::Label, page.notes_title, theme.accent);
        float y = area.y + kNotesTitle;
        for (std::string_view note : page.notes) y += list.paragraph({area.x, y, area.w, area.bottom() - y}, ui::TextStyle::Caption, note, theme.ink_soft);
    }

    constexpr std::array<ui::Hint, 2> hints{{{"←→", "Switch tab"}, kBackHint}};
    if (hint_bar(list, hints, in.pointer, window.x) == kBackHint.key) pop(app);
}

void enter_credits(App& app) {
    app.credits_view = {};
    if (!app.credits.sections.empty()) return;
    auto loaded = assets::read_file(assets::join_path(app.options.directory, assets::kCreditsFile));
    app.credits.parse(loaded ? std::move(*loaded) : std::string{kMissingCredits});
}

void run_credits(App& app, const ui::NavInput& in, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    const ui::Typography& type = list.typography();
    CreditsState& state = app.credits_view;
    if (in.back || in.ok) {
        pop(app);
        return;
    }

    const Rect window = window_area(list).inset(std::max(0.0f, (window_area(list).w - kCreditsWidth) * 0.5f), 0.0f);
    list.scrim(theme.veil.faded(0.8f));
    const Rect view = ui::draw(list, ui::Panel{"Credits", {}}, window);
    const Rect text = view.left_slice(view.w - 22.0f);

    if (!state.measured) {
        state.heights.clear();
        state.total = 0.0f;
        for (const CreditSection& section : app.credits.sections) {
            state.heights.push_back(measure_section(list, section, text.w));
            state.total += state.heights.back();
        }
        state.measured = true;
    }
    const float limit = std::max(0.0f, state.total - kSectionGap - view.h);
    const float dragged = in.pointer.down && in.pointer.dragged ? -in.pointer.delta.y : 0.0f;
    state.scroll = std::clamp(state.scroll + kScrollStep * (static_cast<float>(in.vertical()) + in.pointer.wheel) + dragged, 0.0f, limit);
    if (dragged != 0.0f) state.shown_scroll = state.scroll;
    state.shown_scroll += (state.scroll - state.shown_scroll) * std::min(1.0f, app.dt * kScrollEase);

    list.push_clip(view.inset(-8.0f, 0.0f));
    float y = view.y - state.shown_scroll;
    for (std::size_t i = 0; i < app.credits.sections.size(); ++i) {
        const CreditSection& section = app.credits.sections[i];
        if (y + state.heights[i] > view.y - 40.0f && y < view.bottom() + 40.0f) {
            const float heading = type.line_height(ui::TextStyle::Heading);
            list.text({text.x, list.baseline_in(y, ui::TextStyle::Heading)}, ui::TextStyle::Heading, section.title, theme.ink);
            list.paragraph({text.x, y + heading + 6.0f, text.w, state.heights[i]}, ui::TextStyle::Body, section.body, theme.ink_soft);
        }
        y += state.heights[i];
    }
    list.pop_clip();

    // Text slides under the edges of the window instead of being cut: a few bands of card colour stand in for a gradient.
    for (int band = 0; band < kFadeBands; ++band) {
        const float alpha = 1.0f - static_cast<float>(band) / static_cast<float>(kFadeBands);
        const float offset = static_cast<float>(band) * kFadeBand;
        list.rect({view.x - 8.0f, view.y + offset, view.w + 16.0f, kFadeBand}, theme.card.faded(alpha));
        list.rect({view.x - 8.0f, view.bottom() - offset - kFadeBand, view.w + 16.0f, kFadeBand}, theme.card.faded(alpha));
    }

    if (limit > 0.0f) {
        const float track_x = view.right() - 4.0f;
        const float thumb = std::max(40.0f, view.h * view.h / (limit + view.h));
        const float top = view.y + (view.h - thumb) * (state.shown_scroll / limit);
        list.line({track_x, view.y}, {track_x, view.bottom()}, 3.0f, theme.line);
        list.line({track_x, top + 1.5f}, {track_x, top + thumb - 1.5f}, 3.0f, theme.muted.faded(0.55f));
    }

    constexpr std::array<ui::Hint, 2> hints{{{"↑↓", "Scroll"}, kBackHint}};
    if (hint_bar(list, hints, in.pointer, window.x) == kBackHint.key) pop(app);
}

}
