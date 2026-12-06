#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "t6club/ui/theme.hpp"
#include "t6club/base/result.hpp"

namespace T6::ui {

enum class Align : std::uint8_t { Left, Center, Right };

// One rasterised glyph: its box in the atlas and where that box sits relative to the pen on the baseline, both in atlas pixels;
// the advance is in virtual pixels so layout does not depend on the resolution the atlas was built for.
struct Glyph {
    std::uint16_t x = 0;
    std::uint16_t y = 0;
    std::uint16_t w = 0;
    std::uint16_t h = 0;
    std::int16_t left = 0;
    std::int16_t top = 0;
    float advance = 0.0f;
};

// Single-channel coverage, row 0 at the top. A solid block at the origin lets shapes and glyphs share one texture and one batch.
struct Atlas {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> alpha;
    // Bumped on every rebuild so the renderer knows to upload again.
    unsigned revision = 0;
    Vec2 solid_uv;
};

// Decodes the next UTF-8 code point and advances `text`; malformed bytes come out as U+FFFD one byte at a time.
char32_t next_codepoint(std::string_view& text);

// The fonts and every TextStyle rasterised into one atlas with stb_truetype at the exact pixel size the screen shows them, so text
// stays crisp at 720p and 1080p. Measuring works in virtual pixels and is the same at any resolution.
class Typography {
public:
    // `faces` are the TTF files of Face::Light, Medium and SemiBold. Kept, since glyphs are rasterised again when the scale changes.
    base::Result<void> load(std::array<std::string, kFaceCount> faces, const Theme& theme = kTheme);
    bool loaded() const { return !faces_[0].empty(); }

    // Rebuilds the atlas for `pixel_scale` real pixels per virtual pixel (1 at 720p, 1.5 at 1080p) unless it already is. A rebuild takes
    // a few tens of milliseconds, so it only happens when the resolution changes. DrawList::begin calls it.
    void prepare(float pixel_scale);

    // Text passes through i18n::tr first, so a label is measured in the language it is drawn in; `measure_literal` is for a string that
    // was translated already.
    float measure(TextStyle style, std::string_view text) const;
    float measure_literal(TextStyle style, std::string_view text) const;
    float line_height(TextStyle style) const { return styles_[index(style)].line_height; }
    float ascent(TextStyle style) const { return styles_[index(style)].ascent; }
    float cap_height(TextStyle style) const { return styles_[index(style)].cap_height; }
    float tracking(TextStyle style) const { return styles_[index(style)].tracking; }

    // Takes the longest prefix of `rest` that fits `width` (breaking after spaces, or mid-word when one word is too long, and always at
    // '\n'), removes it from `rest` and returns it without its trailing spaces.
    std::string_view wrap_line(TextStyle style, std::string_view& rest, float width) const;
    float wrapped_height(TextStyle style, std::string_view text, float width) const;

    // Missing code points fall back to '?'; a Digits style also lacks letters.
    const Glyph& glyph(TextStyle style, char32_t codepoint) const;
    // Pair kerning from the font's GPOS table, in virtual pixels. Accented letters kern like their base letter.
    float kerning(TextStyle style, char32_t left, char32_t right) const;

    const Atlas& atlas() const { return atlas_; }
    float pixel_scale() const { return pixel_scale_; }

private:
    struct Style {
        Face face = Face::Medium;
        Charset charset = Charset::Latin1;
        float size = 16.0f;
        float tracking = 0.0f;
        float line_height = 20.0f;
        float ascent = 0.0f;
        float cap_height = 0.0f;
        float em = 0.0f;
        std::array<std::int16_t, 256> slot{};
        std::vector<std::pair<char32_t, std::int16_t>> extra;
        std::vector<Glyph> glyphs;
        std::int16_t fallback = 0;
    };

    static constexpr std::size_t index(TextStyle style) { return static_cast<std::size_t>(style); }
    std::int16_t slot_of(const Style& style, char32_t codepoint) const;

    std::array<std::string, kFaceCount> faces_;
    // Kerning of printable ASCII pairs in font units, row = left glyph.
    std::array<std::vector<std::int16_t>, kFaceCount> kerning_;
    std::array<Style, kTextStyleCount> styles_;
    Atlas atlas_;
    float pixel_scale_ = 0.0f;
};

}
