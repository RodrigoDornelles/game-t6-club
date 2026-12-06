#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "t6club/ui/geometry.hpp"
#include "t6club/ui/theme.hpp"
#include "t6club/ui/typography.hpp"

namespace T6::ui {

// A GL texture name for DrawList::image. kAtlasTexture is the typography atlas the renderer owns.
using TextureId = std::uint32_t;
inline constexpr TextureId kAtlasTexture = 0;
inline constexpr std::uint32_t kMaxQuadsPerCommand = 4096;

// Already in target pixels (y down). Every primitive is quads of these; the fragment shader turns `corner`, `radius` and `stroke` into
// an antialiased rounded box (see assets/shaders/ui.frag), so a card, a circle, a capsule line and a glyph all share one shader.
struct Vertex {
    float x = 0.0f;
    float y = 0.0f;
    float u = 0.0f;
    float v = 0.0f;
    // Offset from the centre of the nearest corner arc, already folded into the positive quadrant.
    float corner_x = 0.0f;
    float corner_y = 0.0f;
    float radius = 0.0f;
    // Half the outline width; 0 fills.
    float stroke = 0.0f;
    // 1 / width of the edge ramp in pixels: 1 for a crisp antialiased edge, small for a blurred shadow.
    float softness = 1.0f;
    std::uint32_t color = 0;
};

struct Clip {
    int x = 0;
    int y = 0;
    int w = -1;
    int h = -1;

    constexpr bool active() const { return w >= 0; }
    constexpr bool operator==(const Clip&) const = default;
};

// A run of quads with the same texture, program and clip: one glDrawElements.
struct DrawCommand {
    std::uint32_t first_quad = 0;
    std::uint32_t quad_count = 0;
    TextureId texture = kAtlasTexture;
    // Plain colour, no shape maths: the cheap program for big translucent areas such as the scrim.
    bool flat = false;
    Clip clip;
};

// Which layout a target asks for: wider than 5:4, taller than 4:5, or anything in between.
enum class Orientation : std::uint8_t { Landscape, Portrait, Square };

// What a screen fills every frame, in virtual pixels; begin() picks the orientation's design box (1280x720, 720x1280 or 960x960), scales
// it to fit the real target and stretches the virtual screen along the spare axis, so nothing is letterboxed and a layout written against
// screen() and safe_area() fills any size. Text lands on whole pixels so it stays as crisp as the atlas. Nothing allocates after the first
// frames: the buffers are reused.
//
//     list.begin(typography, width, height);
//     list.scrim(list.theme().veil);
//     ui::draw(list, ui::Card{"Local Match", "Two players, one remote"}, rect, focus.emphasis(0));
//     renderer.draw(list, target);
class DrawList {
public:
    explicit DrawList(const Theme& theme = kTheme);

    void begin(Typography& typography, int width, int height);

    const Theme& theme() const { return *theme_; }
    const Typography& typography() const { return *typography_; }
    Rect screen() const { return {0.0f, 0.0f, size_.x, size_.y}; }
    Rect safe_area() const { return screen().inset(size_.x * theme_->safe_margin, size_.y * theme_->safe_margin); }
    Orientation orientation() const { return orientation_; }
    // Where a pointer (0..1 over the framebuffer) lands in virtual pixels.
    Vec2 locate(float x, float y) const { return {(x * static_cast<float>(width_) - origin_.x) / scale_, (y * static_cast<float>(height_) - origin_.y) / scale_}; }
    float pixel_scale() const { return scale_; }
    int target_width() const { return width_; }
    int target_height() const { return height_; }

    // Multiplies the alpha of everything drawn afterwards, for fading a whole screen in or out.
    void set_opacity(float opacity) { opacity_ = opacity; }
    float opacity() const { return opacity_; }

    // Clips everything drawn until the matching pop_clip to `area` (intersected with the enclosing clip).
    void push_clip(Rect area);
    void pop_clip();

    // Covers the whole target, letterbox included, with the flat program. Call it first: it is the veil between the 3D scene and the menu.
    void scrim(Color color);
    void rect(Rect area, Color color, float radius = 0.0f);
    // An outline of `width` lying inside `area`'s edge.
    void outline(Rect area, Color color, float width, float radius = 0.0f);
    // A blurred copy of the rounded box, pushed down by `drop`; `blur` is the width of the fade.
    void shadow(Rect area, Color color, float blur, float radius = 0.0f, float drop = 0.0f);
    void circle(Vec2 centre, float radius, Color color);
    void ring(Vec2 centre, float radius, float width, Color color);
    // A capsule from `from` to `to` (round caps).
    void line(Vec2 from, Vec2 to, float width, Color color);
    // A textured quad. `texture` is a GL texture name (RGBA); kAtlasTexture samples the font atlas instead.
    void image(TextureId texture, Rect area, Color tint = {255, 255, 255, 255}, Rect uv = {0.0f, 0.0f, 1.0f, 1.0f});

    // One line with its baseline at `baseline.y`; `baseline.x` is the left edge, the centre or the right edge by `align`. Returns the width.
    float text(Vec2 baseline, TextStyle style, std::string_view utf8, Color color, Align align = Align::Left);
    // One line centred vertically on its cap height inside `box`, which is what looks centred to the eye.
    void label(Rect box, TextStyle style, std::string_view utf8, Color color, Align align = Align::Left);
    // Wrapped inside box.w from box.y down, never past box.bottom(). Returns the height used.
    float paragraph(Rect box, TextStyle style, std::string_view utf8, Color color, Align align = Align::Left);
    // Baseline of a line whose line box starts at `top`, for laying text out by its line box.
    float baseline_in(float top, TextStyle style) const;

    std::span<const Vertex> vertices() const { return vertices_; }
    std::span<const DrawCommand> commands() const { return commands_; }
    std::size_t quad_count() const { return vertices_.size() / 4; }

private:
    float place_text(Vec2 baseline, TextStyle style, std::string_view translated, Color color, Align align);
    void shape(Vec2 centre, Vec2 half, Vec2 axis, float radius, float stroke, float softness, Color color);
    void push_quad(const Vertex& a, const Vertex& b, const Vertex& c, const Vertex& d, TextureId texture, bool flat);
    Vec2 to_pixels(Vec2 p) const { return {p.x * scale_ + origin_.x, p.y * scale_ + origin_.y}; }

    const Theme* theme_;
    Typography* typography_ = nullptr;
    int width_ = 0;
    int height_ = 0;
    float scale_ = 1.0f;
    Vec2 origin_;
    Vec2 size_{kVirtualWidth, kVirtualHeight};
    Orientation orientation_ = Orientation::Landscape;
    float opacity_ = 1.0f;
    std::vector<Vertex> vertices_;
    std::vector<DrawCommand> commands_;
    std::vector<Clip> clips_;
};

}
