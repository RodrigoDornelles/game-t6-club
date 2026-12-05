#include "ui/widgets.hpp"

#include <array>
#include <charconv>
#include <cmath>

namespace pingping::ui {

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

bool is_joiner(std::string_view word) { return word == "+" || word == "/" || word == "or"; }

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
    const Rect r = lifted(theme, area, focus);
    elevation(list, r, theme.radius_card, focus);
    list.rect(r, theme.card, theme.radius_card);
    list.outline(r, theme.accent.faded(focus), theme.focus_ring, theme.radius_card);

    const Rect inner = r.inset(theme.padding - 2.0f, theme.padding - 4.0f);
    if (!card.tag.empty()) list.text({inner.x, inner.y + type.cap_height(TextStyle::Label)}, TextStyle::Label, card.tag, mix(theme.muted, theme.accent, focus));
    list.text({inner.right() - 8.0f * (1.0f - focus), inner.y + type.cap_height(TextStyle::Heading)}, TextStyle::Heading, "→", theme.accent.faded(focus),
              Align::Right);

    const float sub_height = card.subtitle.empty() ? 0.0f : std::min(type.wrapped_height(sub, card.subtitle, inner.w), 2.0f * type.line_height(sub));
    const Rect subtitle{inner.x, inner.bottom() - sub_height, inner.w, sub_height};
    list.paragraph(subtitle, sub, card.subtitle, theme.muted);
    const float title_top = subtitle.y - type.line_height(TextStyle::Heading) - (sub_height > 0.0f ? 2.0f : 0.0f);
    list.text({inner.x, list.baseline_in(title_top, TextStyle::Heading)}, TextStyle::Heading, card.title, theme.ink);
}

void draw(DrawList& list, const Button& button, Rect area, float focus) {
    const Theme& theme = list.theme();
    const Rect r = area.scaled(1.0f + theme.focus_scale * focus);
    const float radius = r.h * 0.5f;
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

void draw(DrawList& list, const Slider& slider, Rect area, float focus) {
    const Theme& theme = list.theme();
    const Typography& type = list.typography();
    row_focus(list, area, focus);
    const Rect inner = area.inset(18.0f, 12.0f);
    const Rect heading = inner.top_slice(type.line_height(TextStyle::Body));

    const bool bipolar = slider.min < 0.0f && slider.max > 0.0f;
    std::array<char, 24> buffer;
    const std::string_view value = format_fixed(buffer, slider.value, slider.decimals, bipolar);
    const float chevron = 16.0f * focus;
    list.label(heading, TextStyle::Body, slider.label, theme.ink);
    list.label(heading.offset(-chevron, 0.0f), TextStyle::Strong, value, theme.ink, Align::Right);
    if (focus > 0.001f) {
        const float value_left = heading.right() - chevron - type.measure(TextStyle::Strong, value);
        list.label({value_left - 18.0f, heading.y, 12.0f, heading.h}, TextStyle::Strong, "‹", theme.accent.faded(focus), Align::Center);
        list.label({heading.right() - 12.0f, heading.y, 12.0f, heading.h}, TextStyle::Strong, "›", theme.accent.faded(focus), Align::Center);
    }

    const float range = slider.max - slider.min;
    const float t = range > 0.0f ? std::clamp((slider.value - slider.min) / range, 0.0f, 1.0f) : 0.0f;
    const float zero = bipolar ? -slider.min / range : 0.0f;
    const float y = inner.bottom() - 8.0f;
    const float x0 = inner.x + 2.0f;
    const float x1 = inner.right() - 2.0f;
    const auto at = [&](float u) { return lerp(x0, x1, u); };
    list.line({x0, y}, {x1, y}, 4.0f, theme.track);
    if (bipolar) list.line({at(zero), y - 7.0f}, {at(zero), y + 7.0f}, 2.0f, theme.track);
    list.line({at(std::min(zero, t)), y}, {at(std::max(zero, t)), y}, 4.0f, theme.accent);

    const Vec2 thumb{at(t), y};
    const float radius = 10.0f + 2.0f * focus;
    list.shadow({thumb.x - radius, thumb.y - radius, 2.0f * radius, 2.0f * radius}, theme.shadow, 6.0f, radius, 1.5f);
    list.circle(thumb, radius, theme.card);
    list.ring(thumb, radius, lerp(1.5f, 3.0f, focus), mix(theme.track, theme.accent, focus));
}

void draw(DrawList& list, const Tabs& tabs, Rect area, float focus) {
    const Theme& theme = list.theme();
    const Typography& type = list.typography();
    constexpr float kGap = 34.0f;
    constexpr std::size_t kMaxTabs = 8;
    const std::size_t count = std::min(tabs.labels.size(), kMaxTabs);
    if (count == 0) return;

    std::array<float, kMaxTabs> x{};
    std::array<float, kMaxTabs> w{};
    float cursor = area.x;
    for (std::size_t i = 0; i < count; ++i) {
        x[i] = cursor;
        w[i] = type.measure(TextStyle::Strong, tabs.labels[i]);
        cursor += w[i] + kGap;
    }

    const float s = std::clamp(tabs.selected, 0.0f, static_cast<float>(count - 1));
    const auto i0 = static_cast<std::size_t>(s);
    const std::size_t i1 = std::min(i0 + 1, count - 1);
    const float f = s - static_cast<float>(i0);
    const float under_x = lerp(x[i0], x[i1], f);
    const float under_w = lerp(w[i0], w[i1], f);

    const float base = area.bottom() - 2.0f;
    list.line({area.x, base}, {area.right(), base}, theme.hairline, theme.line);
    if (focus > 0.001f) list.rect({under_x - 14.0f, area.y + 2.0f, under_w + 28.0f, area.h - 12.0f}, theme.accent_wash.faded(focus), (area.h - 12.0f) * 0.5f);
    const Rect text_box{area.x, area.y + 2.0f, area.w, area.h - 12.0f};
    for (std::size_t i = 0; i < count; ++i) {
        const float nearness = std::max(0.0f, 1.0f - std::abs(s - static_cast<float>(i)));
        const Color color = mix(theme.muted, mix(theme.ink, theme.accent, focus), nearness);
        list.label({x[i], text_box.y, w[i], text_box.h}, TextStyle::Strong, tabs.labels[i], color);
    }
    list.line({under_x + 1.5f, base - 1.0f}, {under_x + under_w - 1.5f, base - 1.0f}, 3.0f, theme.accent);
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

float measure(const DrawList& list, std::span<const Hint> hints) {
    float width = 0.0f;
    for (const Hint& hint : hints) width += keycap_width(list, hint.key) + 10.0f + list.typography().measure(TextStyle::Caption, hint.action) + 28.0f;
    return hints.empty() ? 0.0f : width - 28.0f;
}

float draw(DrawList& list, std::span<const Hint> hints, Vec2 origin) {
    const Theme& theme = list.theme();
    const Typography& type = list.typography();
    const float baseline = origin.y + type.cap_height(TextStyle::Caption) * 0.5f;
    float x = origin.x;
    for (const Hint& hint : hints) {
        x += keycap(list, hint.key, {x, origin.y}) + 10.0f;
        x += list.text({x, baseline}, TextStyle::Caption, hint.action, theme.muted) + 28.0f;
    }
    return hints.empty() ? 0.0f : x - 28.0f - origin.x;
}

}
