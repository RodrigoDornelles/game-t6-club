#pragma once

#include "t6club/base/pointer.hpp"
#include "t6club/game/input.hpp"
#include "t6club/game/moves.hpp"

namespace T6::game {

// Every threshold of the pointer play in one place. Distances are fractions of the screen's shorter side, times are seconds.
inline constexpr float kDragDistance = 0.07f;
// Down for this long without moving is a hold, shorter and released is a click. The controller then needs kHoldTime of the held button
// itself, so a press is power from kHoldAfter + kHoldTime on and a push (one tap) if let go before.
inline constexpr float kHoldAfter = 0.18f;
// After a click or a drag, another click within this joins it (double, triple, or the second tap of a drop or a curl).
inline constexpr float kFollowGap = 0.25f;
// The press and the pause of each tap sent to the controller; the pause stays well under kChordGap so the taps stay one chord.
inline constexpr float kTapTime = 0.05f;
inline constexpr float kTapPause = 0.05f;
inline constexpr int kMostTaps = 3;

// Turns a mouse or a finger into what a remote's pad would do, so the same Controller plays it:
//   click                       one tap of the action button, click-click two, click-click-click three
//   press and hold              the action button held, released with the pointer
//   drag up / left / right      the arrow held with one tap (counter, angle left, angle right), a click after it adds a tap (rocket, curls)
//   drag down                   the arrow down with one tap (block), a click after it makes it a drop
// A stroke is sent once the pointer has been still for kFollowGap, since what follows decides which stroke it is.
class Gesture {
public:
    void set_aspect(float aspect);
    // Forgets everything; a press that is already down is ignored until it is let go, as when a menu item was clicked to get here.
    void reset();

    PadState update(const base::Pointer& pointer, float dt);

private:
    enum class Phase : std::uint8_t { Idle, Pressed, Holding, Dragging, Waiting };

    void begin_script();
    PadState advance_script(float dt);

    Phase phase_ = Phase::Idle;
    bool armed_ = false;
    float aspect_ = 16.0f / 9.0f;
    float x_ = 0.0f;
    float y_ = 0.0f;
    float age_ = 0.0f;
    Dir dir_ = Dir::None;
    int pending_ = 0;
    int script_taps_ = 0;
    Dir script_dir_ = Dir::None;
    float script_clock_ = 0.0f;
};

}
