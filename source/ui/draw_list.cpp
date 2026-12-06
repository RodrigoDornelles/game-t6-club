#include "t6club/ui/draw_list.hpp"

#include "t6club/i18n/catalog.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace T6::ui {

namespace {

// Deep inside every shape: the corner terms vanish and coverage is 1. Exactly representable in fp16, the fragment precision on Mali-400.
constexpr float kInside = -4096.0f;

constexpr float kPortraitBelow = 0.8f;
constexpr float kLandscapeAbove = 1.25f;
constexpr float kSquareBox = 960.0f;

// Indexed by Orientation.
constexpr std::array<Vec2, 3> kDesignBox{{{kVirtualWidth, kVirtualHeight}, {kVirtualHeight, kVirtualWidth}, {kSquareBox, kSquareBox}}};

Orientation orientation_of(float aspect) {
    if (aspect >= kLandscapeAbove) return Orientation::Landscape;
    return aspect <= kPortraitBelow ? Orientation::Portrait : Orientation::Square;
}

}

DrawList::DrawList(const Theme& theme) : theme_{&theme} {
    vertices_.reserve(4 * 2048);
    commands_.reserve(32);
    clips_.reserve(8);
}

void DrawList::begin(Typography& typography, int width, int height) {
    typography_ = &typography;
    width_ = width;
    height_ = height;
    const auto w = static_cast<float>(std::max(width, 1));
    const auto h = static_cast<float>(std::max(height, 1));
    orientation_ = orientation_of(w / h);
    const Vec2 box = kDesignBox[static_cast<std::size_t>(orientation_)];
    scale_ = std::min(w / box.x, h / box.y);
    size_ = {w / scale_, h / scale_};
    origin_ = {};
    opacity_ = 1.0f;
    vertices_.clear();
    commands_.clear();
    clips_.clear();
    typography.prepare(scale_);
}

void DrawList::push_clip(Rect area) {
    const Vec2 a = to_pixels({area.x, area.y});
    const Vec2 b = to_pixels({area.right(), area.bottom()});
    Clip clip{static_cast<int>(std::floor(a.x)), static_cast<int>(std::floor(a.y)), std::max(0, static_cast<int>(std::ceil(b.x) - std::floor(a.x))),
              std::max(0, static_cast<int>(std::ceil(b.y) - std::floor(a.y)))};
    if (!clips_.empty()) {
        const Clip& outer = clips_.back();
        const int x0 = std::max(clip.x, outer.x);
        const int y0 = std::max(clip.y, outer.y);
        const int x1 = std::min(clip.x + clip.w, outer.x + outer.w);
        const int y1 = std::min(clip.y + clip.h, outer.y + outer.h);
        clip = {x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
    }
    clips_.push_back(clip);
}

void DrawList::pop_clip() {
    if (!clips_.empty()) clips_.pop_back();
}

void DrawList::push_quad(const Vertex& a, const Vertex& b, const Vertex& c, const Vertex& d, TextureId texture, bool flat) {
    const Clip clip = clips_.empty() ? Clip{} : clips_.back();
    if (clip.active() && (clip.w == 0 || clip.h == 0)) return;
    const auto quads = static_cast<std::uint32_t>(vertices_.size() / 4);
    if (commands_.empty() || commands_.back().texture != texture || commands_.back().flat != flat || !(commands_.back().clip == clip) ||
        commands_.back().quad_count >= kMaxQuadsPerCommand) {
        commands_.push_back({quads, 0, texture, flat, clip});
    }
    ++commands_.back().quad_count;
    vertices_.insert(vertices_.end(), {a, b, c, d});
}

// Four quads, one per quadrant, each reaching from the centre to its corner: inside a quadrant the folded corner offset is affine, so
// the GPU interpolates it exactly and the fragment shader only sees small numbers near the edges.
void DrawList::shape(Vec2 centre, Vec2 half, Vec2 axis, float radius, float stroke, float softness, Color color) {
    if (half.x <= 0.0f || half.y <= 0.0f || color.a == 0) return;
    const std::uint32_t packed = color.faded(opacity_).packed();
    const Vec2 across{-axis.y, axis.x};
    const float r = std::min({radius, half.x, half.y});
    const float pad = 0.5f / softness + 1.0f;
    const Vec2 reach{half.x + pad, half.y + pad};
    const Vec2 uv = typography_->atlas().solid_uv;
    constexpr std::array<Vec2, 4> kQuadrants{{{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}}};
    constexpr std::array<Vec2, 4> kCorners{{{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}}};
    for (const Vec2 quadrant : kQuadrants) {
        std::array<Vertex, 4> quad;
        for (std::size_t i = 0; i < 4; ++i) {
            const Vec2 local{kCorners[i].x * reach.x, kCorners[i].y * reach.y};
            const Vec2 p = centre + axis * (local.x * quadrant.x) + across * (local.y * quadrant.y);
            quad[i] = {p.x, p.y, uv.x, uv.y, local.x - (half.x - r), local.y - (half.y - r), r, stroke, softness, packed};
        }
        push_quad(quad[0], quad[1], quad[2], quad[3], kAtlasTexture, false);
    }
}

void DrawList::scrim(Color color) {
    const std::uint32_t packed = color.faded(opacity_).packed();
    const auto w = static_cast<float>(width_);
    const auto h = static_cast<float>(height_);
    const auto corner = [&](float x, float y) { return Vertex{x, y, 0.0f, 0.0f, kInside, kInside, 0.0f, 0.0f, 1.0f, packed}; };
    push_quad(corner(0.0f, 0.0f), corner(w, 0.0f), corner(w, h), corner(0.0f, h), kAtlasTexture, true);
}

void DrawList::rect(Rect area, Color color, float radius) {
    shape(to_pixels(area.center()), area.size() * (0.5f * scale_), {1.0f, 0.0f}, radius * scale_, 0.0f, 1.0f, color);
}

void DrawList::outline(Rect area, Color color, float width, float radius) {
    shape(to_pixels(area.center()), area.size() * (0.5f * scale_), {1.0f, 0.0f}, radius * scale_, width * scale_ * 0.5f, 1.0f, color);
}

void DrawList::shadow(Rect area, Color color, float blur, float radius, float drop) {
    const float blur_pixels = std::max(1.0f, blur * scale_);
    shape(to_pixels(area.offset(0.0f, drop).center()), area.size() * (0.5f * scale_), {1.0f, 0.0f}, radius * scale_, 0.0f, 1.0f / blur_pixels, color);
}

void DrawList::circle(Vec2 centre, float radius, Color color) {
    const float r = radius * scale_;
    shape(to_pixels(centre), {r, r}, {1.0f, 0.0f}, r, 0.0f, 1.0f, color);
}

void DrawList::ring(Vec2 centre, float radius, float width, Color color) {
    const float r = radius * scale_;
    shape(to_pixels(centre), {r, r}, {1.0f, 0.0f}, r, width * scale_ * 0.5f, 1.0f, color);
}

void DrawList::line(Vec2 from, Vec2 to, float width, Color color) {
    const Vec2 a = to_pixels(from);
    const Vec2 b = to_pixels(to);
    const Vec2 span = b - a;
    const float length = span.length();
    const Vec2 axis = length > 1e-4f ? span * (1.0f / length) : Vec2{1.0f, 0.0f};
    const float half_width = width * scale_ * 0.5f;
    shape((a + b) * 0.5f, {length * 0.5f + half_width, half_width}, axis, half_width, 0.0f, 1.0f, color);
}

void DrawList::image(TextureId texture, Rect area, Color tint, Rect uv) {
    const std::uint32_t packed = tint.faded(opacity_).packed();
    const Vec2 a = to_pixels({area.x, area.y});
    const Vec2 b = to_pixels({area.right(), area.bottom()});
    const auto corner = [&](float x, float y, float u, float v) { return Vertex{x, y, u, v, kInside, kInside, 0.0f, 0.0f, 1.0f, packed}; };
    push_quad(corner(a.x, a.y, uv.x, uv.y), corner(b.x, a.y, uv.right(), uv.y), corner(b.x, b.y, uv.right(), uv.bottom()), corner(a.x, b.y, uv.x, uv.bottom()), texture,
              false);
}

float DrawList::text(Vec2 baseline, TextStyle style, std::string_view utf8, Color color, Align align) {
    return place_text(baseline, style, i18n::tr(utf8), color, align);
}

float DrawList::place_text(Vec2 baseline, TextStyle style, std::string_view utf8, Color color, Align align) {
    const Typography& type = *typography_;
    const float width = align == Align::Left ? 0.0f : type.measure_literal(style, utf8);
    constexpr std::array<float, 3> kAnchor{0.0f, 0.5f, 1.0f};
    const Vec2 start = to_pixels({baseline.x - width * kAnchor[static_cast<std::size_t>(align)], baseline.y});
    const float pen_y = std::round(start.y);
    const std::uint32_t packed = color.faded(opacity_).packed();
    const Atlas& atlas = type.atlas();
    const float to_u = 1.0f / static_cast<float>(atlas.width);
    const float to_v = 1.0f / static_cast<float>(atlas.height);
    const float spacing = type.tracking(style) * scale_;

    float pen_x = start.x;
    char32_t previous = 0;
    while (!utf8.empty()) {
        const char32_t c = next_codepoint(utf8);
        pen_x += type.kerning(style, previous, c) * scale_;
        const Glyph& g = type.glyph(style, c);
        if (g.w > 0 && color.a > 0) {
            const float x0 = std::round(pen_x) + g.left;
            const float y0 = pen_y + g.top;
            const float x1 = x0 + g.w;
            const float y1 = y0 + g.h;
            const float u0 = g.x * to_u;
            const float v0 = g.y * to_v;
            const float u1 = (g.x + g.w) * to_u;
            const float v1 = (g.y + g.h) * to_v;
            const auto corner = [&](float x, float y, float u, float v) { return Vertex{x, y, u, v, kInside, kInside, 0.0f, 0.0f, 1.0f, packed}; };
            push_quad(corner(x0, y0, u0, v0), corner(x1, y0, u1, v0), corner(x1, y1, u1, v1), corner(x0, y1, u0, v1), kAtlasTexture, false);
        }
        pen_x += g.advance * scale_ + spacing;
        previous = c;
    }
    return align == Align::Left ? (previous ? (pen_x - start.x - spacing) / scale_ : 0.0f) : width;
}

float DrawList::baseline_in(float top, TextStyle style) const {
    return top + (typography_->line_height(style) + typography_->cap_height(style)) * 0.5f;
}

void DrawList::label(Rect box, TextStyle style, std::string_view utf8, Color color, Align align) {
    constexpr std::array<float, 3> kAnchor{0.0f, 0.5f, 1.0f};
    const float x = box.x + box.w * kAnchor[static_cast<std::size_t>(align)];
    text({x, box.y + (box.h + typography_->cap_height(style)) * 0.5f}, style, utf8, color, align);
}

float DrawList::paragraph(Rect box, TextStyle style, std::string_view utf8, Color color, Align align) {
    constexpr std::array<float, 3> kAnchor{0.0f, 0.5f, 1.0f};
    const float x = box.x + box.w * kAnchor[static_cast<std::size_t>(align)];
    utf8 = i18n::tr(utf8);
    const float step = typography_->line_height(style);
    float top = box.y;
    while (!utf8.empty() && top + step <= box.bottom() + 0.5f) {
        const std::string_view line = typography_->wrap_line(style, utf8, box.w);
        place_text({x, baseline_in(top, style)}, style, line, color, align);
        top += step;
    }
    return top - box.y;
}

}
