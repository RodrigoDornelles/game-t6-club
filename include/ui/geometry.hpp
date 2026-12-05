#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pingping::ui {

// Every ui coordinate is a virtual pixel, y down. A landscape screen is at least 1280x720 of them, a portrait one at least 720x1280 and
// a squarish one at least 960x960; DrawList scales the box to fit the real target and lets the virtual screen grow along the spare axis.
inline constexpr float kVirtualWidth = 1280.0f;
inline constexpr float kVirtualHeight = 720.0f;

struct Vec2 {
    float x{};
    float y{};

    constexpr Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(float s) const { return {x * s, y * s}; }
    constexpr float dot(Vec2 o) const { return x * o.x + y * o.y; }
    float length() const { return std::sqrt(dot(*this)); }
};

struct Rect {
    float x{};
    float y{};
    float w{};
    float h{};

    constexpr float right() const { return x + w; }
    constexpr float bottom() const { return y + h; }
    constexpr Vec2 center() const { return {x + w * 0.5f, y + h * 0.5f}; }
    constexpr Vec2 size() const { return {w, h}; }

    constexpr Rect inset(float dx, float dy) const { return {x + dx, y + dy, w - 2.0f * dx, h - 2.0f * dy}; }
    constexpr Rect inset(float d) const { return inset(d, d); }
    constexpr Rect offset(float dx, float dy) const { return {x + dx, y + dy, w, h}; }
    // Grows or shrinks around the centre, as a focused card does.
    constexpr Rect scaled(float s) const { return {x + w * (1.0f - s) * 0.5f, y + h * (1.0f - s) * 0.5f, w * s, h * s}; }

    constexpr Rect top_slice(float height) const { return {x, y, w, height}; }
    constexpr Rect bottom_slice(float height) const { return {x, bottom() - height, w, height}; }
    constexpr Rect left_slice(float width) const { return {x, y, width, h}; }
    constexpr Rect right_slice(float width) const { return {right() - width, y, width, h}; }
    // Drops the first `amount` pixels from the top, as a layout cursor does.
    constexpr Rect below(float amount) const { return {x, y + amount, w, h - amount}; }

    // Cell `index` of `count` equal columns separated by `gap`.
    constexpr Rect column(int index, int count, float gap) const {
        const float cell = (w - gap * static_cast<float>(count - 1)) / static_cast<float>(count);
        return {x + (cell + gap) * static_cast<float>(index), y, cell, h};
    }
    constexpr Rect row(int index, int count, float gap) const {
        const float cell = (h - gap * static_cast<float>(count - 1)) / static_cast<float>(count);
        return {x, y + (cell + gap) * static_cast<float>(index), w, cell};
    }

    constexpr bool contains(Vec2 p) const { return p.x >= x && p.x < right() && p.y >= y && p.y < bottom(); }
};

constexpr Rect intersect(Rect a, Rect b) {
    const float x0 = std::max(a.x, b.x);
    const float y0 = std::max(a.y, b.y);
    const float x1 = std::min(a.right(), b.right());
    const float y1 = std::min(a.bottom(), b.bottom());
    return {x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)};
}

// Straight (not premultiplied) 8-bit sRGB.
struct Color {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;

    static constexpr Color hex(std::uint32_t rgb, float alpha = 1.0f) {
        return {static_cast<std::uint8_t>(rgb >> 16), static_cast<std::uint8_t>(rgb >> 8), static_cast<std::uint8_t>(rgb),
                static_cast<std::uint8_t>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f)};
    }

    constexpr Color with_alpha(float alpha) const { return {r, g, b, static_cast<std::uint8_t>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f)}; }
    constexpr Color faded(float factor) const { return {r, g, b, static_cast<std::uint8_t>(static_cast<float>(a) * std::clamp(factor, 0.0f, 1.0f) + 0.5f)}; }

    constexpr std::uint32_t packed() const {
        return static_cast<std::uint32_t>(r) | static_cast<std::uint32_t>(g) << 8 | static_cast<std::uint32_t>(b) << 16 | static_cast<std::uint32_t>(a) << 24;
    }
};

constexpr Color mix(Color from, Color to, float t) {
    const auto channel = [t](std::uint8_t a, std::uint8_t b) {
        return static_cast<std::uint8_t>(static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * std::clamp(t, 0.0f, 1.0f) + 0.5f);
    };
    return {channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b), channel(from.a, to.a)};
}

constexpr float lerp(float a, float b, float t) { return a + (b - a) * t; }

constexpr float smooth(float t) {
    const float c = std::clamp(t, 0.0f, 1.0f);
    return c * c * (3.0f - 2.0f * c);
}

constexpr float ease_out(float t) {
    const float c = 1.0f - std::clamp(t, 0.0f, 1.0f);
    return 1.0f - c * c * c;
}

// Moves `value` toward `target` at a pace that covers 0..1 in `duration` seconds; pair it with smooth() or ease_out() when drawing.
constexpr float approach(float value, float target, float dt, float duration) {
    const float step = duration > 0.0f ? dt / duration : 1.0f;
    return value < target ? std::min(target, value + step) : std::max(target, value - step);
}

}
