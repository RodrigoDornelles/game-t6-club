#include <algorithm>
#include <array>
#include <span>
#include <string_view>

#include "app/layout.hpp"
#include "app/screens.hpp"
#include "assets/files.hpp"

namespace pingping::app {

namespace {

using ui::Rect;

constexpr std::array<std::string_view, 2> kComboTabs{"Remote", "Joystick"};

// GDD 2.2: what the timing of a chord asks of the player.
constexpr std::array<std::string_view, 3> kTimingBasics{
    "Start a stroke as soon as the ball is coming back to you; pressing early costs nothing, the swing waits for the ball.",
    "Hold the arrow before the first press. Taps count together when they follow within about a fifth of a second.",
    "A hold loads the stroke and plays it on release, or by itself as the ball arrives: the longer, the faster.",
};

constexpr float kColumnGap = 56.0f;
constexpr float kScrollStep = 84.0f;
constexpr float kScrollEase = 14.0f;
constexpr float kSectionGap = 26.0f;
constexpr float kCreditsWidth = 780.0f;
constexpr int kFadeBands = 6;
constexpr float kFadeBand = 4.0f;
constexpr std::string_view kMissingCredits = "Credits\nCredits.txt was not found next to the content file.";

float column_of(std::span<const ui::KeyValue> rows, Rect area, ui::DrawList& list) { return ui::draw(list, ui::Table{rows}, area); }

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
    const int step = in.horizontal() + static_cast<int>(in.next) - static_cast<int>(in.previous);
    if (step != 0) state.tab = (state.tab + step + 2) % 2;
    app.focus.update(1, app.dt, theme.focus_time);
    state.shown_tab = ui::approach(state.shown_tab, static_cast<float>(state.tab), app.dt, 0.2f);

    const Rect window = window_area(list);
    list.scrim(theme.veil.faded(0.8f));
    const Rect content = ui::draw(list, ui::Panel{"Combos", "Hold the arrow, then press the button."}, window);
    ui::draw(list, ui::Tabs{kComboTabs, ui::smooth(state.shown_tab)}, content.top_slice(ui::kTabsHeight), app.focus.emphasis(0));

    const std::span<const ui::KeyValue> rows = state.tab == 0 ? std::span<const ui::KeyValue>{app.book.remote} : std::span<const ui::KeyValue>{app.book.joystick};
    const Rect table = content.below(ui::kTabsHeight + 10.0f);
    const Rect left = table.column(0, 2, kColumnGap);
    const Rect right = table.column(1, 2, kColumnGap);
    const std::size_t half = (rows.size() + 1) / 2;
    column_of(rows.first(half), left, list);
    column_of(rows.subspan(half), right, list);

    const Rect timing = content.bottom_slice(112.0f);
    list.text({timing.x, timing.y + 14.0f}, ui::TextStyle::Label, "TIMING", theme.accent);
    float y = timing.y + 26.0f;
    for (std::string_view line : kTimingBasics) y += list.paragraph({timing.x, y, timing.w, 48.0f}, ui::TextStyle::Caption, line, theme.ink_soft);

    constexpr std::array<ui::Hint, 2> hints{{{"←→", "Switch tab"}, kBackHint}};
    hint_bar(list, hints, list.safe_area().x);
}

void enter_credits(App& app) {
    app.credits_view = {};
    if (!app.credits.sections.empty()) return;
    auto loaded = assets::read_file(assets::join_path(app.options.directory, "Credits.txt"));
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

    const Rect safe = list.safe_area();
    const Rect window = window_area(list).inset((window_area(list).w - kCreditsWidth) * 0.5f, 0.0f);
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
    state.scroll = std::clamp(state.scroll + kScrollStep * static_cast<float>(in.vertical()), 0.0f, limit);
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
    hint_bar(list, hints, safe.x);
}

}
