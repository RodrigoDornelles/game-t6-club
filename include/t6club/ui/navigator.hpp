#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "t6club/base/pointer.hpp"
#include "t6club/ui/geometry.hpp"

namespace T6::ui {

// What is held this frame. Recommended mapping (the libretro adapter fills it):
//   up/down/left/right  RetroPad D-pad, left stick past 0.5, keyboard arrows, remote arrows
//   ok                  RetroPad A, B or START (a remote's OK and the keyboard's Enter arrive as one of them)
//   back                RetroPad X or Y, keyboard Backspace; RetroArch keeps Escape for itself
//   previous / next     RetroPad L1 / R1, keyboard Page Up / Page Down (tab switching)
//   look                RetroPad SELECT, keyboard C: hide the menu and look around the scene where a screen allows it
//   pointer             mouse or touch over the framebuffer
struct Nav {
    base::Pointer pointer;
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool ok = false;
    bool back = false;
    bool previous = false;
    bool next = false;
    bool look = false;
};

enum class Dir : std::uint8_t { None, Up, Down, Left, Right };

// The pointer in virtual pixels with its edges. `moved` is only true when it really moved, so hovering never fights the arrows; a press
// that wanders further than kDragSlop is a drag, and a release that was not one is a tap (a click).
struct PointerInput {
    Vec2 at;
    Vec2 delta;
    bool present = false;
    bool moved = false;
    bool down = false;
    bool pressed = false;
    bool released = false;
    bool dragged = false;
    float wheel = 0.0f;

    constexpr bool tapped() const { return released && !dragged; }
};

// Presses for this frame: arrows fire on the press and then repeat while held; ok, back, previous, next and look fire once per press.
struct NavInput {
    Dir move = Dir::None;
    bool ok = false;
    bool back = false;
    bool previous = false;
    bool next = false;
    bool look = false;
    PointerInput pointer;

    // -1 for left, +1 for right, 0 otherwise: the step for a slider or a toggle under focus.
    constexpr int horizontal() const { return move == Dir::Right ? 1 : move == Dir::Left ? -1 : 0; }
    constexpr int vertical() const { return move == Dir::Down ? 1 : move == Dir::Up ? -1 : 0; }
};

// Turns held buttons into presses with edge detection and key repeat; time comes from dt, so the pace is the same at any frame rate.
// `screen` is the virtual size the pointer is mapped onto (DrawList::screen()).
class Navigator {
public:
    NavInput update(const Nav& held, float dt, Vec2 screen = {kVirtualWidth, kVirtualHeight});
    // Swallows whatever is held until it is released, e.g. after a screen change so the press that caused it does not act again.
    void hold_until_released() {
        latched_ = true;
        pressing_ = false;
    }

    static constexpr float kRepeatDelay = 0.38f;
    static constexpr float kRepeatInterval = 0.085f;
    static constexpr float kDragSlop = 14.0f;

private:
    std::array<float, 4> held_for_{-1.0f, -1.0f, -1.0f, -1.0f};
    std::array<float, 4> next_fire_{};
    std::array<bool, 5> buttons_{};
    bool latched_ = false;
    bool pointer_was_present_ = false;
    bool pointer_was_down_ = false;
    Vec2 pointer_at_;
    bool pressing_ = false;
    bool press_dragged_ = false;
    Vec2 press_at_;
};

inline constexpr std::size_t kMaxFocusable = 32;

// One bit per item, set when it can take focus: a disabled card is still laid out and drawn, but arrows, hover and clicks pass it by.
using ItemMask = std::uint32_t;
inline constexpr ItemMask kEveryItem = ~ItemMask{0};
constexpr bool enabled(ItemMask mask, int index) { return index >= 0 && index < 32 && (mask >> index & 1u) != 0; }
constexpr ItemMask without(ItemMask mask, int index) { return mask & ~(ItemMask{1} << index); }

// The enabled item under `at`, or -1.
int hit(std::span<const Rect> items, Vec2 at, ItemMask mask = kEveryItem);

// Which item has focus and how far each item's emphasis has eased toward it (0 rest, 1 focused). Items are only rects: moving picks
// the nearest item in the pressed direction (spatial navigation, as TV launchers do), so a screen never writes neighbour tables; the
// pointer is hit-tested against the same rects.
//
//     const NavInput in = navigator.update(nav, dt, list.screen().size());
//     const std::array<Rect, 3> items{bust_row, skirt_row, done_button};
//     const int clicked = focus.point(items, in.pointer);
//     if (focus.current() == kBust && in.horizontal() != 0) bust += 0.05f * in.horizontal();
//     else focus.move(items, in.move);
//     focus.update(items.size(), dt, list.theme().focus_time);
//     draw(list, Slider{"Bust", bust, -1.0f, 1.0f}, items[kBust], focus.emphasis(kBust));
class Focus {
public:
    int current() const { return current_; }
    void set(int index) { current_ = index; }
    // Moves focus from the current item along `dir`; returns false (and keeps focus) when nothing lies that way.
    bool move(std::span<const Rect> items, Dir dir, ItemMask mask = kEveryItem);
    // Hover (only when the pointer moved) and a press put focus on the item under the pointer; a tap released on the item it was pressed
    // on returns that item, else -1.
    int point(std::span<const Rect> items, const PointerInput& pointer, ItemMask mask = kEveryItem);
    // The item a press started on while it is still down (a slider being dragged), else -1.
    int grabbed() const { return grabbed_; }
    // Eases every emphasis toward its target over `duration` seconds; call once per frame with the count of focusable items.
    void update(std::size_t count, float dt, float duration);
    // Eased 0..1 for item `index`, ready to hand to a widget's draw.
    float emphasis(int index) const;

private:
    int current_ = 0;
    int grabbed_ = -1;
    std::array<float, kMaxFocusable> progress_{};
};

// The enabled item nearest to `from` along `dir`, or -1. Items overlapping on the cross axis win over diagonal ones.
int nearest_in_direction(std::span<const Rect> items, int from, Dir dir, ItemMask mask = kEveryItem);

}
