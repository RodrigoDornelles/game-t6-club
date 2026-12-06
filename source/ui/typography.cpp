#include "t6club/ui/typography.hpp"

#include "t6club/i18n/catalog.hpp"

#include <algorithm>
#include <cmath>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include <stb_truetype.h>

namespace T6::ui {

namespace {

constexpr char32_t kAsciiFirst = 0x20;
constexpr char32_t kAsciiLast = 0x7E;
constexpr std::size_t kAsciiCount = kAsciiLast - kAsciiFirst + 1;

constexpr std::array<char32_t, 16> kExtras{0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026,
                                           0x2190, 0x2191, 0x2192, 0x2193, 0x2212, 0x20AC, 0x2039, 0x203A};
constexpr std::u32string_view kDigits = U"0123456789 +-:/.·–−";

// U+00C0..U+00FF mapped to the ASCII letter they kern like; '\0' for the symbols in that range.
constexpr std::string_view kKernBase{"AAAAAAACEEEEIIIIDNOOOOO\0OUUUUYTsaaaaaaaceeeeiiiidnooooo\0ouuuuyty", 64};

constexpr int kSolidSize = 4;
constexpr int kPadding = 1;
constexpr int kMaxAtlasWidth = 2048;

bool init_font(stbtt_fontinfo& info, const std::string& data) {
    const auto* bytes = reinterpret_cast<const unsigned char*>(data.data());
    const int offset = stbtt_GetFontOffsetForIndex(bytes, 0);
    return offset >= 0 && stbtt_InitFont(&info, bytes, offset) != 0;
}

std::vector<char32_t> codepoints_of(Charset charset) {
    std::vector<char32_t> list;
    if (charset == Charset::Digits) return {kDigits.begin(), kDigits.end()};
    list.reserve(kAsciiCount + 96 + kExtras.size());
    for (char32_t c = kAsciiFirst; c <= kAsciiLast; ++c) list.push_back(c);
    for (char32_t c = 0xA0; c <= 0xFF; ++c) list.push_back(c);
    list.insert(list.end(), kExtras.begin(), kExtras.end());
    return list;
}

int kern_index(char32_t c) {
    if (c >= kAsciiFirst && c <= kAsciiLast) return static_cast<int>(c - kAsciiFirst);
    if (c >= 0xC0 && c <= 0xFF && kKernBase[c - 0xC0] != '\0') return kKernBase[c - 0xC0] - static_cast<int>(kAsciiFirst);
    return -1;
}

int power_of_two_above(int value) {
    int size = 64;
    while (size < value) size *= 2;
    return size;
}

}

char32_t next_codepoint(std::string_view& text) {
    const auto byte = [&](std::size_t i) { return static_cast<unsigned char>(text[i]); };
    const unsigned char lead = byte(0);
    const int length = lead < 0x80 ? 1 : (lead >> 5) == 0x6 ? 2 : (lead >> 4) == 0xE ? 3 : (lead >> 3) == 0x1E ? 4 : 0;
    if (length == 0 || static_cast<std::size_t>(length) > text.size()) {
        text.remove_prefix(1);
        return 0xFFFD;
    }
    constexpr std::array<unsigned char, 5> kLeadMask{0, 0x7F, 0x1F, 0x0F, 0x07};
    char32_t value = lead & kLeadMask[static_cast<std::size_t>(length)];
    for (int i = 1; i < length; ++i) {
        if ((byte(static_cast<std::size_t>(i)) & 0xC0) != 0x80) {
            text.remove_prefix(1);
            return 0xFFFD;
        }
        value = (value << 6) | (byte(static_cast<std::size_t>(i)) & 0x3F);
    }
    text.remove_prefix(static_cast<std::size_t>(length));
    return value;
}

base::Result<void> Typography::load(std::array<std::string, kFaceCount> faces, const Theme& theme) {
    faces_ = std::move(faces);
    std::array<stbtt_fontinfo, kFaceCount> info{};
    for (std::size_t f = 0; f < kFaceCount; ++f) {
        if (!init_font(info[f], faces_[f])) {
            faces_ = {};
            return base::fail("font " + std::to_string(f) + " is not a TrueType file");
        }
        std::array<int, kAsciiCount> glyph_of{};
        for (std::size_t c = 0; c < kAsciiCount; ++c) glyph_of[c] = stbtt_FindGlyphIndex(&info[f], static_cast<int>(kAsciiFirst + c));
        kerning_[f].assign(kAsciiCount * kAsciiCount, 0);
        for (std::size_t a = 0; a < kAsciiCount; ++a) {
            for (std::size_t b = 0; b < kAsciiCount; ++b) kerning_[f][a * kAsciiCount + b] = static_cast<std::int16_t>(stbtt_GetGlyphKernAdvance(&info[f], glyph_of[a], glyph_of[b]));
        }
    }

    for (std::size_t s = 0; s < kTextStyleCount; ++s) {
        const TextSpec& spec = theme.text[s];
        Style& style = styles_[s];
        const stbtt_fontinfo& font = info[static_cast<std::size_t>(spec.face)];
        style.face = spec.face;
        style.charset = spec.charset;
        style.size = spec.size;
        style.tracking = spec.tracking;
        style.line_height = std::round(spec.size * spec.line_height);
        style.em = stbtt_ScaleForMappingEmToPixels(&font, spec.size);

        int ascent = 0;
        int descent = 0;
        int gap = 0;
        stbtt_GetFontVMetrics(&font, &ascent, &descent, &gap);
        style.ascent = static_cast<float>(ascent) * style.em;
        int x0 = 0;
        int y0 = 0;
        int x1 = 0;
        int y1 = 0;
        stbtt_GetCodepointBox(&font, 'H', &x0, &y0, &x1, &y1);
        style.cap_height = static_cast<float>(y1) * style.em;

        style.slot.fill(-1);
        style.extra.clear();
        style.glyphs.clear();
        for (char32_t c : codepoints_of(spec.charset)) {
            if (stbtt_FindGlyphIndex(&font, static_cast<int>(c)) == 0) continue;
            int advance = 0;
            int bearing = 0;
            stbtt_GetCodepointHMetrics(&font, static_cast<int>(c), &advance, &bearing);
            const auto slot = static_cast<std::int16_t>(style.glyphs.size());
            style.glyphs.push_back({.advance = static_cast<float>(advance) * style.em});
            if (c < style.slot.size()) {
                style.slot[c] = slot;
            } else {
                style.extra.emplace_back(c, slot);
            }
        }
        const std::int16_t question = slot_of(style, U'?');
        style.fallback = question >= 0 ? question : slot_of(style, U' ');
        if (style.fallback < 0) style.fallback = 0;
    }
    pixel_scale_ = 0.0f;
    return {};
}

std::int16_t Typography::slot_of(const Style& style, char32_t codepoint) const {
    if (codepoint < style.slot.size()) return style.slot[codepoint];
    const auto found = std::find_if(style.extra.begin(), style.extra.end(), [&](const auto& entry) { return entry.first == codepoint; });
    return found == style.extra.end() ? std::int16_t{-1} : found->second;
}

void Typography::prepare(float pixel_scale) {
    if (pixel_scale <= 0.0f) return;
    if (!loaded() || std::abs(pixel_scale - pixel_scale_) < 1e-4f) return;
    pixel_scale_ = pixel_scale;

    std::array<stbtt_fontinfo, kFaceCount> info{};
    for (std::size_t f = 0; f < kFaceCount; ++f) init_font(info[f], faces_[f]);

    struct Item {
        std::uint8_t style;
        std::int16_t slot;
        int glyph;
        int w;
        int h;
    };
    std::vector<Item> items;
    items.reserve(1700);
    long area = 0;
    for (std::size_t s = 0; s < kTextStyleCount; ++s) {
        Style& style = styles_[s];
        const stbtt_fontinfo& font = info[static_cast<std::size_t>(style.face)];
        const float scale = style.em * pixel_scale;
        const std::vector<char32_t> codepoints = codepoints_of(style.charset);
        for (char32_t c : codepoints) {
            const std::int16_t slot = slot_of(style, c);
            if (slot < 0) continue;
            const int glyph = stbtt_FindGlyphIndex(&font, static_cast<int>(c));
            int x0 = 0;
            int y0 = 0;
            int x1 = 0;
            int y1 = 0;
            stbtt_GetGlyphBitmapBox(&font, glyph, scale, scale, &x0, &y0, &x1, &y1);
            Glyph& g = style.glyphs[static_cast<std::size_t>(slot)];
            g.w = static_cast<std::uint16_t>(x1 - x0);
            g.h = static_cast<std::uint16_t>(y1 - y0);
            g.left = static_cast<std::int16_t>(x0);
            g.top = static_cast<std::int16_t>(y0);
            if (g.w == 0 || g.h == 0) continue;
            items.push_back({static_cast<std::uint8_t>(s), slot, glyph, g.w, g.h});
            area += static_cast<long>(g.w + 2 * kPadding) * (g.h + 2 * kPadding);
        }
    }

    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.h != b.h ? a.h > b.h : a.w > b.w; });
    const int width = std::min(kMaxAtlasWidth, power_of_two_above(static_cast<int>(std::ceil(std::sqrt(static_cast<double>(area) * 1.15)))));

    int pen_x = kSolidSize + 2 * kPadding;
    int pen_y = 0;
    int shelf = kSolidSize + 2 * kPadding;
    for (Item& item : items) {
        const int w = item.w + 2 * kPadding;
        const int h = item.h + 2 * kPadding;
        if (pen_x + w > width) {
            pen_x = 0;
            pen_y += shelf;
            shelf = 0;
        }
        Glyph& g = styles_[item.style].glyphs[static_cast<std::size_t>(item.slot)];
        g.x = static_cast<std::uint16_t>(pen_x + kPadding);
        g.y = static_cast<std::uint16_t>(pen_y + kPadding);
        pen_x += w;
        shelf = std::max(shelf, h);
    }

    atlas_.width = width;
    atlas_.height = power_of_two_above(pen_y + shelf);
    atlas_.alpha.assign(static_cast<std::size_t>(atlas_.width) * static_cast<std::size_t>(atlas_.height), 0);
    for (int y = 0; y < kSolidSize; ++y) {
        std::fill_n(atlas_.alpha.begin() + (y + kPadding) * atlas_.width + kPadding, kSolidSize, std::uint8_t{255});
    }
    atlas_.solid_uv = {(kPadding + kSolidSize * 0.5f) / static_cast<float>(atlas_.width), (kPadding + kSolidSize * 0.5f) / static_cast<float>(atlas_.height)};

    for (const Item& item : items) {
        const Style& style = styles_[item.style];
        const Glyph& g = style.glyphs[static_cast<std::size_t>(item.slot)];
        const float scale = style.em * pixel_scale;
        stbtt_MakeGlyphBitmap(&info[static_cast<std::size_t>(style.face)], &atlas_.alpha[static_cast<std::size_t>(g.y) * static_cast<std::size_t>(atlas_.width) + g.x], g.w, g.h,
                              atlas_.width, scale, scale, item.glyph);
    }
    ++atlas_.revision;
}

const Glyph& Typography::glyph(TextStyle style, char32_t codepoint) const {
    static constexpr Glyph kNothing{};
    const Style& s = styles_[index(style)];
    if (s.glyphs.empty()) return kNothing;
    const std::int16_t slot = slot_of(s, codepoint);
    return s.glyphs[static_cast<std::size_t>(slot >= 0 ? slot : s.fallback)];
}

float Typography::kerning(TextStyle style, char32_t left, char32_t right) const {
    const int a = kern_index(left);
    const int b = kern_index(right);
    if (a < 0 || b < 0) return 0.0f;
    const Style& s = styles_[index(style)];
    const std::vector<std::int16_t>& table = kerning_[static_cast<std::size_t>(s.face)];
    if (table.empty()) return 0.0f;
    return static_cast<float>(table[static_cast<std::size_t>(a) * kAsciiCount + static_cast<std::size_t>(b)]) * s.em;
}

float Typography::measure(TextStyle style, std::string_view text) const { return measure_literal(style, i18n::tr(text)); }

float Typography::measure_literal(TextStyle style, std::string_view text) const {
    const float spacing = styles_[index(style)].tracking;
    float width = 0.0f;
    char32_t previous = 0;
    while (!text.empty()) {
        const char32_t c = next_codepoint(text);
        width += kerning(style, previous, c) + glyph(style, c).advance + spacing;
        previous = c;
    }
    return previous ? width - spacing : 0.0f;
}

std::string_view Typography::wrap_line(TextStyle style, std::string_view& rest, float width) const {
    const float spacing = styles_[index(style)].tracking;
    const std::string_view source = rest;
    std::string_view cursor = rest;
    std::size_t line_end = 0;
    std::size_t resume = 0;
    float x = 0.0f;
    char32_t previous = 0;
    const auto cut = [&](std::size_t end, std::size_t next) {
        std::string_view line = source.substr(0, end);
        while (!line.empty() && line.back() == ' ') line.remove_suffix(1);
        rest = source.substr(next);
        while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
        return line;
    };

    while (!cursor.empty()) {
        const std::size_t at = source.size() - cursor.size();
        const char32_t c = next_codepoint(cursor);
        if (c == U'\n') return cut(at, at + 1);
        const float advance = kerning(style, previous, c) + glyph(style, c).advance;
        if (c != U' ' && x + advance > width && at > 0) return line_end > 0 ? cut(line_end, resume) : cut(at, at);
        if (c == U' ' && previous != U' ') line_end = at;
        x += advance + spacing;
        previous = c;
        if (c == U' ') resume = source.size() - cursor.size();
    }
    return cut(source.size(), source.size());
}

float Typography::wrapped_height(TextStyle style, std::string_view text, float width) const {
    text = i18n::tr(text);
    int lines = 0;
    while (!text.empty()) {
        wrap_line(style, text, width);
        ++lines;
    }
    return static_cast<float>(lines) * line_height(style);
}

}
