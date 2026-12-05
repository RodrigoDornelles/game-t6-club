#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "ui/geometry.hpp"

namespace pingping::ui {

// What is held this frame. Recommended mapping (the libretro adapter fills it):
//   up/down/left/right  RetroPad D-pad, left stick past 0.5, keyboard arrows, remote arrows
//   ok                  RetroPad A or START (a remote's OK and the keyboard's Enter usually arrive as A)
//   back                RetroPad B (a remote's Back usually arrives as B), keyboard Backspace; RetroArch keeps Escape for itself
//   previous / next     RetroPad L1 / R1, keyboard Page Up / Page Down (tab switching)
struct Nav {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool ok = false;
    bool back = false;
    bool previous = false;
    bool next = false;
};

enum class Dir : std::uint8_t { None, Up, Down, Left, Right };

// Presses for this frame: arrows fire on the press and then repeat while held; ok, back, previous and next fire once per press.
struct NavInput {
    Dir move = Dir::None;
    bool ok = false;
    bool back = false;
    bool previous = false;
    bool next = false;

    // -1 for left, +1 for right, 0 otherwise: the step for a slider or a toggle under focus.
    constexpr int horizontal() const { return move == Dir::Right ? 1 : move == Dir::Left ? -1 : 0; }
    constexpr int vertical() const { return move == Dir::Down ? 1 : move == Dir::Up ? -1 : 0; }
};

// Turns held buttons into presses with edge detection and key repeat; time comes from dt, so the pace is the same at any frame rate.
class Navigator {
public:
    NavInput update(const Nav& held, float dt);
    // Swallows whatever is held until it is released, e.g. after a screen change so the press that caused it does not act again.
    void hold_until_released() { latched_ = true; }

    static constexpr float kRepeatDelay = 0.38f;
    static constexpr float kRepeatInterval = 0.085f;

private:
    std::array<float, 4> held_for_{-1.0f, -1.0f, -1.0f, -1.0f};
    std::array<float, 4> next_fire_{};
    std::array<bool, 4> buttons_{};
    bool latched_ = false;
};

inline constexpr std::size_t kMaxFocusable = 32;

// Which item has focus and how far each item's emphasis has eased toward it (0 rest, 1 focused). Items are only rects: moving picks
// the nearest item in the pressed direction (spatial navigation, as TV launchers do), so a screen never writes neighbour tables.
//
//     const NavInput in = navigator.update(nav, dt);
//     const std::array<Rect, 3> items{bust_row, skirt_row, done_button};
//     if (focus.current() == kBust && in.horizontal() != 0) bust += 0.05f * in.horizontal();
//     else focus.move(items, in.move);
//     focus.update(items.size(), dt, list.theme().focus_time);
//     draw(list, Slider{"Bust", bust, -1.0f, 1.0f}, items[kBust], focus.emphasis(kBust));
class Focus {
public:
    int current() const { return current_; }
    void set(int index) { current_ = index; }
    // Moves focus from the current item along `dir`; returns false (and keeps focus) when nothing lies that way.
    bool move(std::span<const Rect> items, Dir dir);
    // Eases every emphasis toward its target over `duration` seconds; call once per frame with the count of focusable items.
    void update(std::size_t count, float dt, float duration);
    // Eased 0..1 for item `index`, ready to hand to a widget's draw.
    float emphasis(int index) const;

private:
    int current_ = 0;
    std::array<float, kMaxFocusable> progress_{};
};

// The item nearest to `from` along `dir`, or -1. Items overlapping on the cross axis win over diagonal ones.
int nearest_in_direction(std::span<const Rect> items, int from, Dir dir);

}
