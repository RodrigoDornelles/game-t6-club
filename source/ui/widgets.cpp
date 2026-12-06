#include "t6club/ui/widgets.hpp"

#include <array>
#include <charconv>
#include <cmath>

namespace T6::ui {

namespace {

constexpr float kKeycapHeight = 30.0f;
constexpr float kKeycapPadding = 10.0f;
constexpr float kKeycapGap = 6.0f;
constexpr std::string_view kMinus = "−";

Rect lifted(const Theme& theme, Rect area, float focus) { return area.scaled(1.0f + theme.focus_scale * focus).offset(0.0f, -theme.focus_lift * focus); }

// Two shadows: a wide ambient one that grows as the card lifts and a tight contact one that keeps the edge grounded.
void elevation(DrawList& list, Rect area, float radius, float focus) {
    const Theme& theme = list.theme();
    list.shadow(area.inset(8.0f, 6.0f), theme.shadow.faded(0.55f + 0.45f * focus), theme.shadow_blur * (1.0f + 0.35f * focus), radius,
                theme.shadow_drop * (1.0f + 0.6f * focus));
    list.shadow(area, theme.shadow.faded(0.5f), theme.contact_blur, radius, 1.5f);
}

void row_focus(DrawList& list, Rect area, float focus) {
    if (focus <= 0.001f) return;
    const Theme& theme = list.theme();
    list.rect(area, theme.paper.faded(focus), theme.radius_control);
    list.outline(area, theme.accent.faded(focus), 2.0f, theme.radius_control);
}

class ScopedOpacity {
public:
    ScopedOpacity(DrawList& list, float factor) : list_{list}, saved_{list.opacity()} { list.set_opacity(saved_ * factor); }
    ~ScopedOpacity() { list_.set_opacity(saved_); }
    ScopedOpacity(const ScopedOpacity&) = delete;
    ScopedOpacity& operator=(const ScopedOpacity&) = delete;

private:
    DrawList& list_;
    float saved_;
};

std::string_view format_fixed(std::array<char, 24>& buffer, float value, int decimals, bool signed_range) {
    constexpr std::array<int, 4> kPowers{1, 10, 100, 1000};
    const int digits = std::clamp(decimals, 0, 3);
    const int scale = kPowers[static_cast<std::size_t>(digits)];
    const long scaled = std::lround(std::abs(value) * static_cast<float>(scale));
    char* out = buffer.data();
    char* const end = buffer.data() + buffer.size();
    if (scaled != 0 && value < 0.0f) out = std::copy(kMinus.begin(), kMinus.end(), out);
    if (scaled != 0 && value > 0.0f && signed_range) *out++ = '+';
    out = std::to_chars(out, end, scaled / scale).ptr;
    if (digits > 0) {
        *out++ = '.';
        std::array<char, 4> fraction{'0', '0', '0', '0'};
        const auto written = std::to_chars(fraction.data(), fraction.data() + fraction.size(), scaled % scale).ptr - fraction.data();
        const int zeros = digits - static_cast<int>(written);
        out = std::fill_n(out, zeros, '0');
        out = std::copy_n(fraction.data(), written, out);
    }
    return {buffer.data(), static_cast<std::size_t>(out - buffer.data())};
}

template <typename Visit>
void for_each_word(std::string_view text, Visit visit) {
    while (!text.empty()) {
        const std::size_t space = text.find(' ');
        const std::string_view word = text.substr(0, space);
        if (!word.empty()) visit(word);
        if (space == std::string_view::npos) break;
        text.remove_prefix(space + 1);
    }
}

bool is_joiner(std::string_view word) {
    const auto first = static_cast<unsigned char>(word.front());
    return word == "+" || word == "/" || word == "›" || (first >= 'a' && first <= 'z');
}

float keycap_width(const DrawList& list, std::string_view key) {
    return std::max(kKeycapHeight, list.typography().measure(TextStyle::Caption, key) + 2.0f * kKeycapPadding);
}

float keys_width(const DrawList& list, std::string_view keys) {
    float width = -kKeycapGap;
    for_each_word(keys, [&](std::string_view word) {
        width += kKeycapGap + (is_joiner(word) ? list.typography().measure(TextStyle::Caption, word) : keycap_width(list, word));
    });
    return std::max(0.0f, width);
}

void draw_keys(DrawList& list, std::string_view keys, Vec2 origin) {
    const Theme& theme = list.theme();
    const float baseline = origin.y + list.typography().cap_height(TextStyle::Caption) * 0.5f;
    float x = origin.x;
    for_each_word(keys, [&](std::string_view word) {
        x += is_joiner(word) ? list.text({x, baseline}, TextStyle::Caption, word, theme.muted) : keycap(list, word, {x, origin.y});
        x += kKeycapGap;
    });
}

}

float keycap(DrawList& list, std::string_view key, Vec2 origin) {
    const Theme& theme = list.theme();
    const float width = keycap_width(list, key);
    const Rect box{origin.x, origin.y - kKeycapHeight * 0.5f, width, kKeycapHeight};
    list.rect(box, theme.paper, 8.0f);
    list.outline(box, theme.track, 1.5f, 8.0f);
    list.label(box, TextStyle::Caption, key, theme.ink, Align::Center);
    return width;
}

void draw(DrawList& list, const Card& card, Rect area, float focus) {
    const Theme& theme = list.theme();
    const TextStyle sub = TextStyle::Caption;
    const Typography& type = list.typography();
    const float lift = card.disabled ? 0.0f : focus;
    const Rect r = lifted(theme, area, lift);
    if (card.disabled) {
        list.rect(r, theme.inert, theme.radius_card);
        list.outline(r, theme.card, 1.5f, theme.radius_card);
    } else {
        elevation(list, r, theme.radius_card, lift);
        list.rect(r, theme.card, theme.radius_card);
        list.outline(r, theme.accent.faded(lift), theme.focus_ring, theme.radius_card);
    }

    const Rect inner = r.inset(theme.padding - 2.0f, theme.padding - 4.0f);
    const Color title_color = card.disabled ? theme.inert_ink : theme.ink;
    const Color quiet = card.disabled ? theme.inert_ink : theme.muted;
    if (!card.tag.empty()) list.text({inner.x, inner.y + type.cap_height(TextStyle::Label)}, TextStyle::Label, card.tag, mix(quiet, theme.accent, lift));
    list.text({inner.right() - 8.0f * (1.0f - lift), inner.y + type.cap_height(TextStyle::Heading)}, TextStyle::Heading, "→", theme.accent.faded(lift),
              Align::Right);

    const float sub_height = card.subtitle.empty() ? 0.0f : std::min(type.wrapped_height(sub, card.subtitle, inner.w), 2.0f * type.line_height(sub));
    const Rect subtitle{inner.x, inner.bottom() - sub_height, inner.w, sub_height};
    list.paragraph(subtitle, sub, card.subtitle, quiet);
    const float title_top = subtitle.y - type.line_height(TextStyle::Heading) - (sub_height > 0.0f ? 2.0f : 0.0f);
    list.text({inner.x, list.baseline_in(title_top, TextStyle::Heading)}, TextStyle::Heading, card.title, title_color);
}

void draw(DrawList& list, const Button& button, Rect area, float focus) {
    const Theme& theme = list.theme();
    const float lift = button.disabled ? 0.0f : focus;
    const Rect r = area.scaled(1.0f + theme.focus_scale * lift);
    const float radius = r.h * 0.5f;
    if (button.disabled) {
        list.rect(r, theme.inert, radius);
        list.outline(r, theme.line, 1.5f, radius);
        list.label(r, TextStyle::Strong, button.label, theme.inert_ink, Align::Center);
        return;
    }
    if (button.primary) {
        list.shadow(r.inset(6.0f, 2.0f), theme.accent.faded(0.30f + 0.25f * focus), 16.0f, radius, 6.0f);
        list.rect(r, theme.accent, radius);
    } else {
        list.shadow(r.inset(6.0f, 2.0f), theme.shadow.faded(0.6f * focus), 16.0f, radius, 5.0f);
        list.rect(r, theme.card, radius);
        list.outline(r, theme.track, 1.5f, radius);
    }
    const float gap = 4.0f;
    list.outline(r.inset(-(gap + theme.focus_ring)), theme.accent.faded(focus), theme.focus_ring, radius + gap + theme.focus_ring);
    list.label(r, TextStyle::Strong, button.label, button.primary ? theme.on_accent : theme.ink, Align::Center);
}

void draw(DrawList& list, const Entry& entry, Rect area, float focus) {
    const Theme& theme = list.theme();
    const float lift = entry.disabled ? 0.0f : focus;
    const Rect r = area.scaled(1.0f + theme.focus_scale * lift);
    const float radius = r.h * 0.3f;
    constexpr float kPad = 20.0f;
    list.rect(r, entry.disabled ? theme.inert : theme.card, radius);
    list.outline(r, entry.disabled ? theme.line : theme.track, 1.5f, radius);
    if (!entry.disabled) {
        const float gap = 4.0f;
        list.outline(r.inset(-(gap + theme.focus_ring)), theme.accent.faded(focus), theme.focus_ring, radius + gap + theme.focus_ring);
    }
    const Rect inner = r.inset(kPad, 0.0f);
    const Color quiet = entry.disabled ? theme.inert_ink : theme.muted;
    list.label(inner, TextStyle::Strong, entry.label, entry.disabled ? theme.inert_ink : theme.ink, Align::Left);
    list.label(inner, TextStyle::Body, entry.detail, quiet, Align::Right);
    const Rect column{inner.right() - kEntryDetailWidth - kEntryColumnWidth, inner.y, kEntryColumnWidth, inner.h};
    list.label(column, TextStyle::Body, entry.column, quiet, Align::Center);
}

void draw(DrawList& list, const Pick& pick, Rect area, float focus) {
    const Theme& theme = list.theme();
    if (pick.disabled) {
        const float radius = theme.radius_card;
        list.rect(area, theme.inert, radius);
        list.outline(area, theme.line, 1.5f, radius);
        const float title_height = list.typography().line_height(TextStyle::Heading);
        const float caption_height = list.typography().line_height(TextStyle::Caption);
        const float top = area.center().y - (title_height + caption_height + 4.0f) * 0.5f;
        list.text({area.center().x, list.baseline_in(top, TextStyle::Heading)}, TextStyle::Heading, pick.title, theme.inert_ink, Align::Center);
        list.text({area.center().x, list.baseline_in(top + title_height + 4.0f, TextStyle::Caption)}, TextStyle::Caption, pick.caption, theme.inert_ink, Align::Center);
        return;
    }
    const Rect r = area.scaled(1.0f + theme.focus_scale * focus);
    const float radius = theme.radius_card;
    list.shadow(r.inset(8.0f, 4.0f), (pick.selected ? theme.accent : theme.shadow).faded((pick.selected ? 0.18f : 0.0f) + 0.35f * focus), 20.0f, radius, 8.0f);
    list.rect(r, pick.selected ? mix(theme.card, theme.accent, 0.08f) : theme.card, radius);
    list.outline(r, pick.selected ? theme.accent : theme.track, pick.selected ? 2.5f : 1.5f, radius);
    const float gap = 4.0f;
    list.outline(r.inset(-(gap + theme.focus_ring)), theme.accent.faded(focus), theme.focus_ring, radius + gap + theme.focus_ring);
    const Rect inner = r.inset(20.0f, 0.0f);
    const float title_height = list.typography().line_height(TextStyle::Heading);
    const float caption_height = list.typography().line_height(TextStyle::Caption);
    const float top = r.center().y - (title_height + caption_height + 4.0f) * 0.5f;
    list.text({r.center().x, list.baseline_in(top, TextStyle::Heading)}, TextStyle::Heading, pick.title, pick.selected ? theme.accent : theme.ink, Align::Center);
    list.text({r.center().x, list.baseline_in(top + title_height + 4.0f, TextStyle::Caption)}, TextStyle::Caption, pick.caption, theme.muted, Align::Center);
    if (pick.selected) list.circle({inner.right() - 6.0f, r.y + 20.0f}, 6.0f, theme.accent);
}

namespace {

constexpr float kTurnButton = 44.0f;
constexpr float kTurnGap = 10.0f;

}

TurnButtons turn_buttons(Rect area) {
    const float y = area.center().y - kTurnButton * 0.5f;
    const float right = area.right() - 14.0f;
    return {{right - 2.0f * kTurnButton - kTurnGap, y, kTurnButton, kTurnButton}, {right - kTurnButton, y, kTurnButton, kTurnButton}};
}

void draw(DrawList& list, const Turn& turn, Rect area, float focus) {
    const Theme& theme = list.theme();
    row_focus(list, area, focus);
    list.label(area.inset(18.0f, 0.0f), TextStyle::Body, turn.label, theme.ink);
    const TurnButtons buttons = turn_buttons(area);
    const std::array<std::pair<Rect, bool>, 2> sides{{{buttons.left, turn.left}, {buttons.right, turn.right}}};
    for (std::size_t i = 0; i < sides.size(); ++i) {
        const auto& [box, pressed] = sides[i];
        const Rect r = pressed ? box.scaled(0.92f) : box;
        list.rect(r, pressed ? theme.accent : theme.card, r.h * 0.5f);
        list.outline(r, pressed ? theme.accent : theme.track, 1.5f, r.h * 0.5f);
        list.label(r, TextStyle::Heading, i == 0 ? "‹" : "›", pressed ? theme.on_accent : theme.accent, Align::Center);
    }
}

void draw(DrawList& list, const Toggle& toggle, Rect area, float focus) {
    const Theme& theme = list.theme();
    row_focus(list, area, focus);
    const Rect inner = area.inset(18.0f, 0.0f);
    list.label(inner, TextStyle::Body, toggle.label, theme.ink);

    const float on = std::clamp(toggle.on, 0.0f, 1.0f);
    const Rect track{inner.right() - 54.0f, area.center().y - 16.0f, 54.0f, 32.0f};
    list.rect(track, mix(theme.track, theme.accent, on), 16.0f);
    const Vec2 knob{lerp(track.x + 16.0f, track.right() - 16.0f, smooth(on)), track.center().y};
    list.shadow({knob.x - 11.0f, knob.y - 11.0f, 22.0f, 22.0f}, theme.shadow, 4.0f, 11.0f, 1.0f);
    list.circle(knob, 12.0f, theme.card);
    list.label({track.x - 140.0f, track.y, 128.0f, track.h}, TextStyle::Caption, on >= 0.5f ? toggle.on_text : toggle.off_text, theme.muted, Align::Right);
}

namespace {

// Where the slider's track runs: the row's width, less the printed ends when it has them.
struct Track {
    float x0;
    float x1;
    float y;
};

Track track_of(const DrawList& list, const Slider& slider, Rect area, std::array<char, 24>& low, std::array<char, 24>& high, std::string_view& low_text,
               std::string_view& high_text) {
    const Rect inner = area.inset(18.0f, 12.0f);
    const bool bipolar = slider.min < 0.0f && slider.max > 0.0f;
    low_text = slider.ends ? format_fixed(low, slider.min, slider.decimals, bipolar) : std::string_view{};
    high_text = slider.ends ? format_fixed(high, slider.max, slider.decimals, bipolar) : std::string_view{};
    const Typography& type = list.typography();
    const float lead = slider.ends ? type.measure(TextStyle::Label, low_text) + 12.0f : 0.0f;
    const float tail = slider.ends ? type.measure(TextStyle::Label, high_text) + 12.0f : 0.0f;
    return {inner.x + 2.0f + lead, inner.right() - 2.0f - tail, inner.bottom() - 8.0f};
}

}

void draw(DrawList& list, const Slider& slider, Rect area, float focus) {
    const Theme& theme = list.theme();
    const Typography& type = list.typography();
    const float lit = slider.disabled ? 0.0f : focus;
    row_focus(list, area, lit);
    const Rect inner = area.inset(18.0f, 12.0f);
    const Rect heading = inner.top_slice(type.line_height(TextStyle::Body));

    const bool bipolar = slider.min < 0.0f && slider.max > 0.0f;
    std::array<char, 24> buffer;
    const std::string_view value = format_fixed(buffer, slider.value, slider.decimals, bipolar);
    const float chevron = 16.0f * lit;
    const Color ink = slider.disabled ? theme.inert_ink : theme.ink;
    list.label(heading, TextStyle::Body, slider.label, ink);
    list.label(heading.offset(-chevron, 0.0f), TextStyle::Strong, value, ink, Align::Right);
    if (lit > 0.001f) {
        const float value_left = heading.right() - chevron - type.measure(TextStyle::Strong, value);
        list.label({value_left - 18.0f, heading.y, 12.0f, heading.h}, TextStyle::Strong, "‹", theme.accent.faded(lit), Align::Center);
        list.label({heading.right() - 12.0f, heading.y, 12.0f, heading.h}, TextStyle::Strong, "›", theme.accent.faded(lit), Align::Center);
    }

    std::array<char, 24> low;
    std::array<char, 24> high;
    std::string_view low_text;
    std::string_view high_text;
    const auto [x0, x1, y] = track_of(list, slider, area, low, high, low_text, high_text);
    if (slider.ends) {
        const float baseline = y + type.cap_height(TextStyle::Label) * 0.5f;
        list.text({inner.x, baseline}, TextStyle::Label, low_text, slider.disabled ? theme.inert_ink : theme.muted);
        list.text({inner.right(), baseline}, TextStyle::Label, high_text, slider.disabled ? theme.inert_ink : theme.muted, Align::Right);
    }

    const float range = slider.max - slider.min;
    const float t = range != 0.0f ? std::clamp((slider.value - slider.min) / range, 0.0f, 1.0f) : 0.0f;
    const float zero = bipolar ? -slider.min / range : 0.0f;
    const auto at = [&](float u) { return lerp(x0, x1, u); };
    list.line({x0, y}, {x1, y}, 4.0f, slider.disabled ? theme.line : theme.track);
    if (slider.disabled) {
        list.circle({at(t), y}, 7.0f, theme.track);
        return;
    }
    if (bipolar) list.line({at(zero), y - 7.0f}, {at(zero), y + 7.0f}, 2.0f, theme.track);
    list.line({at(std::min(zero, t)), y}, {at(std::max(zero, t)), y}, 4.0f, theme.accent);

    const Vec2 thumb{at(t), y};
    const float radius = 10.0f + 2.0f * lit;
    list.shadow({thumb.x - radius, thumb.y - radius, 2.0f * radius, 2.0f * radius}, theme.shadow, 6.0f, radius, 1.5f);
    list.circle(thumb, radius, theme.card);
    list.ring(thumb, radius, lerp(1.5f, 3.0f, lit), mix(theme.track, theme.accent, lit));
}

float value_at(const DrawList& list, const Slider& slider, Rect area, float x) {
    std::array<char, 24> low;
    std::array<char, 24> high;
    std::string_view low_text;
    std::string_view high_text;
    const Track track = track_of(list, slider, area, low, high, low_text, high_text);
    const float t = track.x1 > track.x0 ? std::clamp((x - track.x0) / (track.x1 - track.x0), 0.0f, 1.0f) : 0.0f;
    return lerp(slider.min, slider.max, t);
}

namespace {

constexpr float kStepButton = 30.0f;
constexpr float kStepGap = 8.0f;
constexpr float kStepValue = 132.0f;
constexpr float kChoicePadding = 18.0f;

}

ChoiceButtons choice_buttons(const DrawList& list, const Choice& choice, Rect area) {
    const Rect inner = area.inset(kChoicePadding, 12.0f);
    const Rect heading = choice.description.empty() ? inner : inner.top_slice(list.typography().line_height(TextStyle::Body));
    const float y = heading.center().y - kStepButton * 0.5f;
    const float next = heading.right() - kStepButton;
    return {{next - 2.0f * kStepGap - kStepValue - kStepButton, y, kStepButton, kStepButton}, {next, y, kStepButton, kStepButton}};
}

void draw(DrawList& list, const Choice& choice, Rect area, float focus) {
    const Theme& theme = list.theme();
    const Typography& type = list.typography();
    row_focus(list, area, focus);
    const Rect inner = area.inset(kChoicePadding, 12.0f);
    const Rect heading = choice.description.empty() ? inner : inner.top_slice(type.line_height(TextStyle::Body));
    const ChoiceButtons buttons = choice_buttons(list, choice, area);
    list.label(heading, TextStyle::Body, choice.label, theme.ink);
    const Rect value{buttons.previous.right() + kStepGap, heading.y, kStepValue, heading.h};
    if (!choice.editable) {
        list.label(heading, TextStyle::Strong, choice.value, theme.ink, Align::Right);
    } else {
        list.label(value, TextStyle::Strong, choice.value, mix(theme.ink, theme.accent, focus), Align::Center);
    }
    const std::array<std::pair<Rect, std::string_view>, 2> sides{{{buttons.previous, "‹"}, {buttons.next, "›"}}};
    for (const auto& [box, glyph] : choice.editable ? sides : std::array<std::pair<Rect, std::string_view>, 2>{}) {
        if (glyph.empty()) continue;
        list.rect(box, theme.card, box.h * 0.5f);
        list.outline(box, mix(theme.track, theme.accent, focus), 1.5f, box.h * 0.5f);
        list.label(box, TextStyle::Strong, glyph, theme.accent, Align::Center);
    }
    if (choice.description.empty()) return;
    const Rect line = inner.bottom_slice(type.line_height(TextStyle::Caption));
    list.label(line, TextStyle::Caption, choice.description, theme.muted);
}

namespace {

constexpr std::size_t kMaxTabs = 8;

// Where each tab label sits; the gap closes up when the labels would not fit.
// A tab may carry a second, quieter line after a newline ("Joystick\nAttacks").
std::pair<std::string_view, std::string_view> split_label(std::string_view label) {
    const std::size_t newline = label.find('\n');
    if (newline == std::string_view::npos) return {label, {}};
    return {label.substr(0, newline), label.substr(newline + 1)};
}

std::size_t tab_layout(const Typography& type, const Tabs& tabs, Rect area, std::array<float, kMaxTabs>& x, std::array<float, kMaxTabs>& w, float& gap) {
    constexpr float kGap = 34.0f;
    constexpr float kTightest = 14.0f;
    const std::size_t count = std::min(tabs.labels.size(), kMaxTabs);
    float total = 0.0f;
    for (std::size_t i = 0; i < count; ++i) {
        const auto [first, second] = split_label(tabs.labels[i]);
        total += w[i] = std::max(type.measure(TextStyle::Strong, first), type.measure(TextStyle::Caption, second));
    }
    gap = count > 1 ? std::clamp((area.w - total) / static_cast<float>(count - 1), kTightest, kGap) : kGap;
    float cursor = area.x;
    for (std::size_t i = 0; i < count; ++i) {
        x[i] = cursor;
        cursor += w[i] + gap;
    }
    return count;
}

}

bool on_at(Rect area, float x) { return x > area.right() - 18.0f - 27.0f; }

void draw(DrawList& list, const Tabs& tabs, Rect area, float focus) {
    const Theme& theme = list.theme();
    const Typography& type = list.typography();
    std::array<float, kMaxTabs> x{};
    std::array<float, kMaxTabs> w{};
    float gap = 0.0f;
    const std::size_t count = tab_layout(type, tabs, area, x, w, gap);
    if (count == 0) return;

    const float s = std::clamp(tabs.selected, 0.0f, static_cast<float>(count - 1));
    const auto i0 = static_cast<std::size_t>(s);
    const std::size_t i1 = std::min(i0 + 1, count - 1);
    const float f = s - static_cast<float>(i0);
    const float under_x = lerp(x[i0], x[i1], f);
    const float under_w = lerp(w[i0], w[i1], f);

    const float base = area.bottom() - 2.0f;
    list.line({area.x, base}, {area.right(), base}, theme.hairline, theme.line);
    const float wash = std::min(14.0f, gap * 0.5f);
    if (focus > 0.001f) list.rect({under_x - wash, area.y + 2.0f, under_w + 2.0f * wash, area.h - 12.0f}, theme.accent_wash.faded(focus), (area.h - 12.0f) * 0.5f);
    const Rect text_box{area.x, area.y + 2.0f, area.w, area.h - 12.0f};
    for (std::size_t i = 0; i < count; ++i) {
        const float nearness = std::max(0.0f, 1.0f - std::abs(s - static_cast<float>(i)));
        const Color color = mix(theme.muted, mix(theme.ink, theme.accent, focus), nearness);
        const auto [first, second] = split_label(tabs.labels[i]);
        if (second.empty()) {
            list.label({x[i], text_box.y, w[i], text_box.h}, TextStyle::Strong, first, color, Align::Center);
            continue;
        }
        const float half = text_box.h * 0.5f;
        list.label({x[i], text_box.y - 3.0f, w[i], half + 3.0f}, TextStyle::Strong, first, color, Align::Center);
        list.label({x[i], text_box.y + half - 4.0f, w[i], half + 4.0f}, TextStyle::Caption, second, mix(theme.muted, color, 0.5f), Align::Center);
    }
    list.line({under_x + 1.5f, base - 1.0f}, {under_x + under_w - 1.5f, base - 1.0f}, 3.0f, theme.accent);
}

int tab_at(const DrawList& list, const Tabs& tabs, Rect area, Vec2 at) {
    std::array<float, kMaxTabs> x{};
    std::array<float, kMaxTabs> w{};
    float gap = 0.0f;
    const std::size_t count = tab_layout(list.typography(), tabs, area, x, w, gap);
    for (std::size_t i = 0; i < count; ++i) {
        if (Rect{x[i] - gap * 0.5f, area.y, w[i] + gap, area.h}.contains(at)) return static_cast<int>(i);
    }
    return -1;
}

Rect draw(DrawList& list, const Panel& panel, Rect area) {
    const Theme& theme = list.theme();
    const Typography& type = list.typography();
    elevation(list, area, theme.radius_card, 0.0f);
    list.rect(area, theme.card, theme.radius_card);

    Rect content = area.inset(theme.padding);
    if (!panel.title.empty()) {
        list.text({content.x, content.y + type.cap_height(TextStyle::Title)}, TextStyle::Title, panel.title, theme.ink);
        content = content.below(type.cap_height(TextStyle::Title) + 14.0f);
    }
    if (!panel.subtitle.empty()) {
        content = content.below(list.paragraph(content, TextStyle::Caption, panel.subtitle, theme.muted));
    }
    return panel.title.empty() && panel.subtitle.empty() ? content : content.below(14.0f);
}

float draw(DrawList& list, const Table& table, Rect area) {
    const Theme& theme = list.theme();
    float y = area.y;
    for (std::size_t i = 0; i < table.rows.size(); ++i) {
        const KeyValue& row = table.rows[i];
        const Rect line{area.x, y, area.w, kTableRowHeight};
        list.label(line, TextStyle::Body, row.key, theme.ink_soft);
        if (table.keycaps) {
            draw_keys(list, row.value, {line.right() - keys_width(list, row.value), line.center().y});
        } else {
            list.label(line, TextStyle::Strong, row.value, theme.ink, Align::Right);
        }
        if (i + 1 < table.rows.size()) list.rect({area.x, line.bottom() - theme.hairline * 0.5f, area.w, theme.hairline}, theme.line);
        y += kTableRowHeight;
    }
    return y - area.y;
}

void draw(DrawList& list, const Toast& toast) {
    constexpr float kIn = 0.22f;
    constexpr float kOut = 0.35f;
    const float alpha = std::clamp(std::min(toast.age / kIn, (toast.life - toast.age) / kOut), 0.0f, 1.0f);
    if (alpha <= 0.0f || toast.text.empty()) return;
    const Theme& theme = list.theme();
    const ScopedOpacity fade{list, alpha};
    const float slide = (1.0f - ease_out(toast.age / kIn)) * 12.0f;
    const float width = list.typography().measure(TextStyle::Body, toast.text) + 2.0f * 26.0f;
    const Rect safe = list.safe_area();
    const Rect pill{safe.center().x - width * 0.5f, safe.bottom() - 50.0f - 8.0f + slide, width, 50.0f};
    list.shadow(pill.inset(6.0f, 4.0f), theme.shadow, 22.0f, 25.0f, 8.0f);
    list.rect(pill, theme.toast, 25.0f);
    list.label(pill, TextStyle::Body, toast.text, theme.on_toast, Align::Center);
}

void draw(DrawList& list, const ScorePill& pill, Vec2 anchor) {
    const Theme& theme = list.theme();
    const Typography& type = list.typography();
    constexpr float kHeight = 50.0f;
    constexpr float kPad = 24.0f;
    constexpr float kNameGap = 14.0f;
    constexpr float kSplit = 20.0f;
    const float slot = type.measure(TextStyle::Score, "00");
    const float home = type.measure(TextStyle::Label, pill.home);
    const float away = type.measure(TextStyle::Label, pill.away);
    const float width = 2.0f * kPad + home + away + 2.0f * (kNameGap + slot + kSplit);
    const Rect r{anchor.x - width * 0.5f, anchor.y, width, kHeight};
    list.shadow(r.inset(8.0f, 4.0f), theme.shadow, 20.0f, kHeight * 0.5f, 6.0f);
    list.rect(r, theme.hud, kHeight * 0.5f);

    std::array<char, 8> home_digits{};
    std::array<char, 8> away_digits{};
    const std::string_view home_points{home_digits.data(), static_cast<std::size_t>(std::to_chars(home_digits.data(), home_digits.data() + 8, pill.home_points).ptr - home_digits.data())};
    const std::string_view away_points{away_digits.data(), static_cast<std::size_t>(std::to_chars(away_digits.data(), away_digits.data() + 8, pill.away_points).ptr - away_digits.data())};

    float x = r.x + kPad;
    list.label({x, r.y, home, kHeight}, TextStyle::Label, pill.home, theme.muted);
    if (pill.serving == 0) list.circle({x - 11.0f, r.center().y}, 3.5f, theme.accent);
    x += home + kNameGap;
    list.label({x, r.y, slot, kHeight}, TextStyle::Score, home_points, theme.ink, Align::Center);
    x += slot + kSplit;
    list.rect({x - 0.5f, r.y + 15.0f, 1.0f, kHeight - 30.0f}, theme.track);
    x += kSplit;
    list.label({x, r.y, slot, kHeight}, TextStyle::Score, away_points, theme.ink, Align::Center);
    x += slot + kNameGap;
    list.label({x, r.y, away, kHeight}, TextStyle::Label, pill.away, theme.muted);
    if (pill.serving == 1) list.circle({x + away + 11.0f, r.center().y}, 3.5f, theme.accent);
}

void draw(DrawList& list, const ScorePill& pill) { draw(list, pill, {list.safe_area().center().x, list.safe_area().y}); }

namespace {

constexpr float kHintCapGap = 10.0f;
constexpr float kHintGap = 28.0f;

float hint_width(const DrawList& list, const Hint& hint) {
    return keycap_width(list, hint.key) + kHintCapGap + list.typography().measure(TextStyle::Caption, hint.action);
}

}

float measure(const DrawList& list, std::span<const Hint> hints) {
    float width = 0.0f;
    for (const Hint& hint : hints) width += hint_width(list, hint) + kHintGap;
    return hints.empty() ? 0.0f : width - kHintGap;
}

int hint_at(const DrawList& list, std::span<const Hint> hints, Vec2 origin, Vec2 at) {
    float x = origin.x;
    for (std::size_t i = 0; i < hints.size(); ++i) {
        const float width = hint_width(list, hints[i]);
        if (Rect{x - kHintGap * 0.5f, origin.y - 22.0f, width + kHintGap, 44.0f}.contains(at)) return static_cast<int>(i);
        x += width + kHintGap;
    }
    return -1;
}

float draw(DrawList& list, std::span<const Hint> hints, Vec2 origin, int hover) {
    const Theme& theme = list.theme();
    const Typography& type = list.typography();
    const float baseline = origin.y + type.cap_height(TextStyle::Caption) * 0.5f;
    float x = origin.x;
    for (std::size_t i = 0; i < hints.size(); ++i) {
        const bool pointed = static_cast<int>(i) == hover;
        const float cap = keycap_width(list, hints[i].key);
        keycap(list, hints[i].key, {x, origin.y});
        if (pointed) list.outline({x, origin.y - kKeycapHeight * 0.5f, cap, kKeycapHeight}, theme.accent, 2.0f, 8.0f);
        x += cap + kHintCapGap;
        x += list.text({x, baseline}, TextStyle::Caption, hints[i].action, pointed ? theme.accent : theme.muted) + kHintGap;
    }
    return hints.empty() ? 0.0f : x - kHintGap - origin.x;
}

void draw(DrawList& list, const Cursor& cursor) {
    const Theme& theme = list.theme();
    constexpr float kRadius = 8.0f;
    list.shadow({cursor.at.x - kRadius, cursor.at.y - kRadius, 2.0f * kRadius, 2.0f * kRadius}, theme.shadow.faded(1.6f), 5.0f, kRadius, 1.5f);
    list.circle(cursor.at, kRadius, cursor.down ? theme.accent : theme.card.with_alpha(0.92f));
    list.ring(cursor.at, kRadius, 2.0f, cursor.down ? theme.on_accent : theme.ink.with_alpha(0.75f));
}

}
