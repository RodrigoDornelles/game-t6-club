#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "t6club/ui/geometry.hpp"

namespace T6::ui {

// The three static Manrope weights in assets/Fonts, in this order.
enum class Face : std::uint8_t { Light, Medium, SemiBold };
inline constexpr std::size_t kFaceCount = 3;

// Which code points a style is rasterised for. Digits keeps big score numbers from costing a whole alphabet of atlas space.
enum class Charset : std::uint8_t { Latin1, Digits };

// The type ladder. Every style is its own rasterised size, so text is pixel-exact at any resolution; add one here and in
// Theme::text, nowhere else.
enum class TextStyle : std::uint8_t { Display, Title, Heading, Body, Strong, Caption, Label, Score };
inline constexpr std::size_t kTextStyleCount = 8;

struct TextSpec {
    Face face;
    float size;
    // Extra space after every glyph, in virtual pixels; the small uppercase Label needs air, the big Display wants it tighter.
    float tracking;
    float line_height;
    Charset charset = Charset::Latin1;
};

struct Theme {
    Color paper = Color::hex(0xF6F3EE);
    Color card = Color::hex(0xFFFFFF);
    Color ink = Color::hex(0x1B1F24);
    Color ink_soft = Color::hex(0x3F454D);
    Color muted = Color::hex(0x6F757D);
    Color line = Color::hex(0xE4DFD6);
    Color track = Color::hex(0xDAD5CB);
    // Club green: the one accent. Deep enough to pass 4.5:1 as text on white, warm against the blue table and sky.
    Color accent = Color::hex(0x1E6B52);
    Color on_accent = Color::hex(0xFFFFFF);
    Color accent_wash = Color::hex(0x1E6B52, 0.10f);
    Color shadow = Color::hex(0x2A241C, 0.16f);
    Color veil = Color::hex(0xF6F3EE, 0.62f);
    Color dim = Color::hex(0x0E1114, 0.45f);
    Color toast = Color::hex(0x1B1F24, 0.94f);
    Color on_toast = Color::hex(0xFFFFFF);
    Color hud = Color::hex(0xFFFFFF, 0.90f);
    // A card or control that cannot be chosen yet: still there, but quieter than the paper around it.
    Color inert = Color::hex(0xF6F3EE, 0.78f);
    Color inert_ink = Color::hex(0x6F757D, 0.70f);

    // A fraction of the screen on every side, whichever way it is turned: what overscan on a TV may crop.
    float safe_margin = 0.05f;
    float gap = 24.0f;
    float padding = 28.0f;
    float radius_card = 22.0f;
    float radius_control = 14.0f;
    float hairline = 1.0f;

    float shadow_blur = 34.0f;
    float shadow_drop = 12.0f;
    float contact_blur = 6.0f;
    float focus_scale = 0.035f;
    float focus_lift = 6.0f;
    float focus_ring = 3.0f;
    float focus_time = 0.16f;
    float fade_time = 0.22f;
    float look_time = 0.2f;

    std::array<TextSpec, kTextStyleCount> text{{
        {Face::Light, 50.0f, -0.6f, 1.14f},
        {Face::SemiBold, 30.0f, -0.3f, 1.2f},
        {Face::SemiBold, 24.0f, -0.1f, 1.25f},
        {Face::Medium, 20.0f, 0.0f, 1.45f},
        {Face::SemiBold, 20.0f, 0.0f, 1.45f},
        {Face::Medium, 17.0f, 0.1f, 1.4f},
        {Face::SemiBold, 14.0f, 1.6f, 1.3f},
        {Face::SemiBold, 30.0f, 0.0f, 1.0f, Charset::Digits},
    }};

    const TextSpec& spec(TextStyle style) const { return text[static_cast<std::size_t>(style)]; }
};

inline constexpr Theme kTheme{};

}
