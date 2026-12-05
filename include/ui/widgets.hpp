#pragma once

#include <span>
#include <string_view>

#include "ui/draw_list.hpp"

namespace pingping::ui {

// Widgets are plain data plus a draw() overload. They keep no state: the screen owns values and a Focus, and hands each widget its
// rect and its eased emphasis (Focus::emphasis, 0 at rest, 1 focused). Strings are views and must live until the frame is drawn.
//
// Suggested sizes in virtual pixels; any other works.
inline constexpr float kButtonHeight = 52.0f;
inline constexpr float kRowHeight = 58.0f;
inline constexpr float kSliderHeight = 74.0f;
inline constexpr float kTabsHeight = 46.0f;
inline constexpr float kTableRowHeight = 46.0f;

// A square-ish white card with a title near the bottom and a quieter subtitle; `tag` is an optional overline ("01", "NEW").
struct Card {
    std::string_view title;
    std::string_view subtitle;
    std::string_view tag;
};
void draw(DrawList& list, const Card& card, Rect area, float focus);

struct Button {
    std::string_view label;
    bool primary = false;
};
void draw(DrawList& list, const Button& button, Rect area, float focus);

// `on` is 0..1 so the knob can glide: feed it an eased value, or just 0 and 1.
struct Toggle {
    std::string_view label;
    float on = 0.0f;
    std::string_view on_text = "On";
    std::string_view off_text = "Off";
};
void draw(DrawList& list, const Toggle& toggle, Rect area, float focus);

// A labelled bar with the value printed at the right. The bar fills from 0 when the range crosses it (the authored body, for the
// trait sliders), else from `min`; left/right on a focused slider is the screen's cue to change `value`.
struct Slider {
    std::string_view label;
    float value = 0.0f;
    float min = 0.0f;
    float max = 1.0f;
    int decimals = 2;
};
void draw(DrawList& list, const Slider& slider, Rect area, float focus);

// Labels in a row with an accent underline under the selected one. `selected` is a float so the underline can slide between tabs.
struct Tabs {
    std::span<const std::string_view> labels;
    float selected = 0.0f;
};
void draw(DrawList& list, const Tabs& tabs, Rect area, float focus);

// A white window with a title. Returns the area left for its content.
struct Panel {
    std::string_view title;
    std::string_view subtitle;
};
Rect draw(DrawList& list, const Panel& panel, Rect area);

struct KeyValue {
    std::string_view key;
    std::string_view value;
};

// Rows of key and value split by hairlines. With `keycaps`, every space-separated word of a value is drawn as a key cap ("A + ↑"
// becomes two caps and a plus), which is how the combos table reads. Returns the height used.
struct Table {
    std::span<const KeyValue> rows;
    bool keycaps = true;
};
float draw(DrawList& list, const Table& table, Rect area);

// A dark pill at the bottom of the safe area that slides in, waits and fades out over `life` seconds; `age` counts up from 0.
struct Toast {
    std::string_view text;
    float age = 0.0f;
    float life = 2.8f;
};
void draw(DrawList& list, const Toast& toast);

// The whole in-match HUD: names and points in one small pill. `serving` is 0 for home, 1 for away, -1 to hide the serve dot.
struct ScorePill {
    std::string_view home;
    std::string_view away;
    int home_points = 0;
    int away_points = 0;
    int serving = -1;
};
// Centred horizontally on `anchor.x` with its top at `anchor.y`; by default the top centre of the safe area.
void draw(DrawList& list, const ScorePill& pill, Vec2 anchor);
void draw(DrawList& list, const ScorePill& pill);

// A row of key caps and what they do ("OK  Select", "←→  Adjust"), starting at `origin` (left edge, vertical centre). Returns its width.
struct Hint {
    std::string_view key;
    std::string_view action;
};
float draw(DrawList& list, std::span<const Hint> hints, Vec2 origin);

// The width draw() would use for `hints`, to put a backing behind them.
float measure(const DrawList& list, std::span<const Hint> hints);

// One key cap centred vertically on `origin.y`, its left edge at `origin.x`. Returns its width.
float keycap(DrawList& list, std::string_view key, Vec2 origin);

}
