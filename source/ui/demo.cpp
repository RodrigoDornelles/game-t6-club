#include "ui/demo.hpp"

#include <array>
#include <cmath>
#include <string_view>

#include "ui/navigator.hpp"
#include "ui/widgets.hpp"

namespace pingping::ui {

namespace {

constexpr float kStep = 1.4f;

enum Item : int { kMatch, kCustomize, kCombos, kCredits, kTabs, kSilhouette, kBust, kGlutes, kSkirt, kReset, kDone, kItemCount };

// The order focus walks in the demo: across the cards, then down the panel.
constexpr std::array<int, kItemCount> kTour{kMatch, kCustomize, kCombos, kCredits, kTabs, kSilhouette, kBust, kGlutes, kSkirt, kDone, kReset};

constexpr std::array<std::string_view, 3> kTabLabels{"Body", "Outfit", "Combos"};

constexpr std::array<KeyValue, 5> kComboRows{{
    {"Topspin", "A + ↑"},
    {"Backspin", "A + ↓"},
    {"Curl", "B + ← / →"},
    {"Slice", "X + ← / →"},
    {"Drop shot", "X + R1"},
}};

constexpr std::array<Hint, 3> kHints{{{"↑↓←→", "Move"}, {"OK", "Select"}, {"Back", "Return"}}};

float emphasis_at(int item, float time) {
    const auto step = static_cast<int>(time / kStep);
    const float since = time - static_cast<float>(step) * kStep;
    const float in = smooth(since / kTheme.focus_time);
    const int now = kTour[static_cast<std::size_t>(step) % kTour.size()];
    const int before = kTour[static_cast<std::size_t>(step + static_cast<int>(kTour.size()) - 1) % kTour.size()];
    return item == now ? in : item == before && step > 0 ? 1.0f - in : 0.0f;
}

// The Combos tab opens while the Combos and Credits cards have focus, so one loop shows both pages.
float selected_tab(float time) {
    constexpr float kOpen = 2.0f * kStep;
    constexpr float kClose = 4.0f * kStep;
    constexpr float kSwitch = 0.25f;
    const float phase = std::fmod(time, kStep * static_cast<float>(kTour.size()));
    return 2.0f * (smooth((phase - kOpen) / kSwitch) - smooth((phase - kClose) / kSwitch));
}

void body_tab(DrawList& list, Rect area, float time) {
    constexpr float kPitch = kSliderHeight + 8.0f;
    const float swing = 0.5f + 0.5f * std::sin(time * 0.9f);
    const std::array<Slider, 3> sliders{{
        {"Silhouette", 0.6f, -1.0f, 1.0f},
        {"Bust", lerp(0.2f, 0.8f, swing), -1.0f, 1.0f},
        {"Glutes", 0.5f, -1.0f, 1.0f},
    }};
    for (std::size_t i = 0; i < sliders.size(); ++i) {
        draw(list, sliders[i], {area.x, area.y + kPitch * static_cast<float>(i), area.w, kSliderHeight}, emphasis_at(kSilhouette + static_cast<int>(i), time));
    }
    const float skirt = smooth(std::fmod(time, 5.0f) - 2.5f);
    draw(list, Toggle{"Skirt", skirt}, {area.x, area.y + 3.0f * kPitch, area.w, kRowHeight}, emphasis_at(kSkirt, time));
}

}

void demo_screen(DrawList& list, float time) {
    const Theme& theme = list.theme();
    const Typography& type = list.typography();
    const Rect safe = list.safe_area();
    list.scrim(theme.veil);

    const Rect left = safe.left_slice(452.0f);
    const float overline = left.y + 34.0f;
    list.text({left.x, overline}, TextStyle::Label, "CLUBHOUSE", theme.accent);
    const float title = list.paragraph({left.x, overline + 14.0f, left.w, 2.0f * type.line_height(TextStyle::Display)}, TextStyle::Display,
                                       "The Tidy Tactical\nTable Tennis TV Club", theme.ink);
    list.paragraph({left.x, overline + 22.0f + title, 460.0f, 60.0f}, TextStyle::Body, "Spin, placement and a little patience.", theme.muted);

    const Rect grid{left.x, 268.0f, left.w, 360.0f};
    const std::array<Card, 4> cards{{
        {"Local Match", "Play a friend", "01"},
        {"Customize", "Body and outfit", "02"},
        {"Combos", "Every stroke", "03"},
        {"Credits", "Who made this", "04"},
    }};
    for (int i = 0; i < 4; ++i) {
        draw(list, cards[static_cast<std::size_t>(i)], grid.row(i / 2, 2, theme.gap).column(i % 2, 2, theme.gap), emphasis_at(i, time));
    }
    draw(list, kHints, {left.x, safe.bottom() - 20.0f});

    const Rect right{safe.right() - 520.0f, 104.0f, 520.0f, safe.bottom() - 4.0f - 104.0f};
    draw(list, ScorePill{"HOME", "AWAY", 7, 5, 0}, {right.center().x, safe.y});

    Rect content = draw(list, Panel{"Customize", {}}, right);
    const float tab = selected_tab(time);
    draw(list, Tabs{kTabLabels, tab}, content.top_slice(kTabsHeight), emphasis_at(kTabs, time));
    content = content.below(kTabsHeight + 14.0f);

    const Rect buttons = content.bottom_slice(kButtonHeight);
    const Rect page = {content.x, content.y, content.w, buttons.y - content.y - 12.0f};
    list.push_clip(page.inset(-14.0f, 0.0f));
    const float slide = tab * 0.5f;
    {
        const float showing = 1.0f - std::min(1.0f, slide);
        const float saved = list.opacity();
        list.set_opacity(saved * showing);
        if (showing > 0.0f) body_tab(list, page.offset(-40.0f * (1.0f - showing), 0.0f).inset(-10.0f, 0.0f), time);
        list.set_opacity(saved * (1.0f - showing));
        if (showing < 1.0f) draw(list, Table{kComboRows}, page.offset(40.0f * showing, 6.0f));
        list.set_opacity(saved);
    }
    list.pop_clip();

    draw(list, Button{"Reset", false}, buttons.left_slice(150.0f), emphasis_at(kReset, time));
    draw(list, Button{"Done", true}, buttons.right_slice(150.0f), emphasis_at(kDone, time));

    const float toast_age = std::fmod(time, 9.0f) - 5.5f;
    if (toast_age >= 0.0f) draw(list, Toast{"Settings saved", toast_age, 2.8f});
}

void demo_hud(DrawList& list, float time) {
    const int rally = static_cast<int>(time / 4.0f);
    draw(list, ScorePill{"HOME", "AWAY", 3 + rally % 8, 2 + (rally * 3) % 7, rally % 2});
    const float toast_age = std::fmod(time, 6.0f) - 1.0f;
    if (toast_age >= 0.0f) draw(list, Toast{"Perfect contact · topspin", toast_age, 2.4f});
}

}
