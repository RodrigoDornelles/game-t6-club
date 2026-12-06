#pragma once

#include <span>
#include <string_view>

#include "t6club/ui/draw_list.hpp"

namespace T6::ui {

// Widgets are plain data plus a draw() overload. They keep no state: the screen owns values and a Focus, and hands each widget its
// rect and its eased emphasis (Focus::emphasis, 0 at rest, 1 focused). Strings are views and must live until the frame is drawn.
//
// Suggested sizes in virtual pixels; any other works.
inline constexpr float kButtonHeight = 52.0f;
inline constexpr float kRowHeight = 58.0f;
inline constexpr float kSliderHeight = 74.0f;
inline constexpr float kTabsHeight = 46.0f;
inline constexpr float kTableRowHeight = 46.0f;
inline constexpr float kChoiceHeight = 82.0f;

// A square-ish white card with a title near the bottom and a quieter subtitle; `tag` is an optional overline ("01", "NEW"). A disabled
// card is drawn flat and pale; leave it out of the screen's ItemMask so focus and the pointer pass it by.
struct Card {
    std::string_view title;
    std::string_view subtitle;
    std::string_view tag;
    bool disabled = false;
};
void draw(DrawList& list, const Card& card, Rect area, float focus);

// One line of a list: the name on the left, then a column centred on itself and a short note at the right edge, in a quiet card that rings
// when focused. The columns are the same width in every line, so they line up down the list. Disabled is greyed.
struct Entry {
    std::string_view label;
    std::string_view column;
    std::string_view detail;
    bool disabled = false;
};
inline constexpr float kEntryColumnWidth = 170.0f;
inline constexpr float kEntryDetailWidth = 64.0f;
void draw(DrawList& list, const Entry& entry, Rect area, float focus);

// A big tile to pick one of a few values side by side: the title, a line under it, and a filled look when it is the chosen one.
struct Pick {
    std::string_view title;
    std::string_view caption;
    bool selected = false;
    bool disabled = false;
};
void draw(DrawList& list, const Pick& pick, Rect area, float focus);

// A row to turn something by holding: a label and two round buttons, ‹ and ›, that light up while pressed (`left` and `right`).
struct Turn {
    std::string_view label;
    bool left = false;
    bool right = false;
};
// Where the two buttons sit in a row of `area`, for hit-testing a pointer.
struct TurnButtons {
    Rect left;
    Rect right;
};
TurnButtons turn_buttons(Rect area);
void draw(DrawList& list, const Turn& turn, Rect area, float focus);

struct Button {
    std::string_view label;
    bool primary = false;
    bool disabled = false;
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
// Whether a pointer at `x` over the toggle's row asks for on: the right half of its track.
bool on_at(Rect area, float x);

// A labelled bar with the value printed at the right. The bar fills from 0 when the range crosses it (the authored body, for the
// trait sliders), else from `min`; left/right on a focused slider is the screen's cue to change `value`. With `ends` the range is printed
// at both ends of the track, so a value reads as how much of the band it takes; a disabled slider is greyed and shows no thumb.
struct Slider {
    std::string_view label;
    float value = 0.0f;
    float min = 0.0f;
    float max = 1.0f;
    int decimals = 2;
    bool ends = false;
    bool disabled = false;
};
void draw(DrawList& list, const Slider& slider, Rect area, float focus);
// The value under a pointer at `x` over the slider's row, for dragging the thumb.
float value_at(const DrawList& list, const Slider& slider, Rect area, float x);

// A setting with a few named values: the label, the value between chevrons and one line saying what the value means. Left and right
// (or a click) are the screen's cue to cycle it. Without a description it is a single row, for a control that left and right drive.
struct Choice {
    std::string_view label;
    std::string_view value;
    std::string_view description;
    // False for a guest who may only read it: no round buttons, the value alone.
    bool editable = true;
};
// The two round buttons that step a Choice, for hit-testing a pointer.
struct ChoiceButtons {
    Rect previous;
    Rect next;
};
ChoiceButtons choice_buttons(const DrawList& list, const Choice& choice, Rect area);
void draw(DrawList& list, const Choice& choice, Rect area, float focus);

// Labels in a row with an accent underline under the selected one. `selected` is a float so the underline can slide between tabs.
struct Tabs {
    std::span<const std::string_view> labels;
    float selected = 0.0f;
};
void draw(DrawList& list, const Tabs& tabs, Rect area, float focus);
// The tab under `at`, or -1.
int tab_at(const DrawList& list, const Tabs& tabs, Rect area, Vec2 at);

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

// Rows of key and value split by hairlines. With `keycaps`, every space-separated word of a value is drawn as a key cap unless it is a
// joiner: punctuation ("+", "/", "›") or a lowercase word ("hold", "or"), drawn as quiet text between the caps. So "↓ › A › A" reads as a
// sequence and "R1 + Y" as a chord. A no-break space keeps two words in one cap ("Left stick"). Returns the height used.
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
// `hover` (an index into `hints`) draws that one as pointed at.
struct Hint {
    std::string_view key;
    std::string_view action;
};
float draw(DrawList& list, std::span<const Hint> hints, Vec2 origin, int hover = -1);

// The width draw() would use for `hints`, to put a backing behind them.
float measure(const DrawList& list, std::span<const Hint> hints);
// The hint under `at` when `hints` are drawn from `origin`, or -1; a hint can be clicked like the key it shows.
int hint_at(const DrawList& list, std::span<const Hint> hints, Vec2 origin, Vec2 at);

// A small ring where the pointer is, drawn last while a menu is up; it fills in while pressed.
struct Cursor {
    Vec2 at;
    bool down = false;
};
void draw(DrawList& list, const Cursor& cursor);

// One key cap centred vertically on `origin.y`, its left edge at `origin.x`. Returns its width.
float keycap(DrawList& list, std::string_view key, Vec2 origin);

}
