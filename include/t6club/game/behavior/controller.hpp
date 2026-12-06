#pragma once

#include <cstdint>

#include "t6club/game/moves.hpp"

namespace T6::game {

// What a player has pressed. A remote has only `action` and the arrows; a joystick adds `strong`, `light`, `block` and `jump` and a left
// stick (-1..1, x to the right, z toward the net) that says where to stand. They never conflict, so both live in the same pad.
struct Pad {
    bool action = false;
    Dir dir = Dir::None;
    float lean_x = 0.0f;
    float lean_z = 0.0f;
    bool strong = false;
    bool light = false;
    bool block = false;
    bool jump = false;
    // The joystick's malice button (R1): whatever stroke is played with it held is the dirty version of it.
    bool malice = false;
};

// Seconds the button must stay down to count as a hold, the longest gap between the taps of one chord, and how long a hold takes
// to be fully charged.
inline constexpr float kHoldTime = 0.18f;
inline constexpr float kChordGap = 0.16f;
inline constexpr float kChargeTime = 0.50f;
// Held longer than this after the charge is full, the player tires of it: the charge sags to half and he starts bouncing on the spot.
inline constexpr float kOverholdTime = 0.25f;
// Held while the ball is far, the button keeps jumping every so often.
inline constexpr float kHopRepeat = 0.30f;
// The quickest a person taps the action button again; a tap that cannot be followed by another one in time is played at once instead of
// waiting out kChordGap.
inline constexpr float kRetap = 0.09f;
// The time to contact when the caller does not know it: no chord is ever hurried.
inline constexpr float kContactUnknown = 1.0e9f;

struct Command {
    bool jump = false;
    bool commit = false;
    Chord chord;
    float charge = 0.0f;
    bool charging = false;
    bool restless = false;
    Chord charge_chord = hold();
    float tendency_x = 0.0f;
    float tendency_z = 0.0f;
};

// Reads one player's buttons, arrows and stick. The stick is always the tendency (where to stand, left/right and closer/back). The jump
// button hops (held, it keeps hopping). While the ball is coming the arrows pick the stroke and the action button is read as a chord:
// tapped once, twice, three times, or held and released. On a joystick the strong button winds up while held and plays when released, the
// light button and the block button play at once, and the arrow held with strong or light gives the stroke its effect. `contact` is the
// seconds until the ball is where it is played: the chord waits kChordGap for another tap, but never past the moment the stroke so far
// would still be swung to a Perfect contact, nor when no further tap could be made in time.
class Controller {
public:
    Command update(Pad pad, Window window, float dt, float contact = kContactUnknown);

private:
    void forget();
    Dir direction_at_press(Dir held) const;
    Command finish();
    Chord chord_of(int count) const;
    bool hurried(int count, float contact) const;

    bool down_ = false;
    float held_ = 0.0f;
    float gap_ = 0.0f;
    float since_press_ = 0.0f;
    int count_ = 0;
    Dir dir_ = Dir::None;
    Dir recent_ = Dir::None;
    float recent_age_ = 1.0f;
    float tendency_x_ = 0.0f;
    float tendency_z_ = 0.0f;
    float hopping_ = 0.0f;
    bool jump_down_ = false;
    bool strong_down_ = false;
    bool light_down_ = false;
    bool block_down_ = false;
    float strong_held_ = 0.0f;
    Dir strong_dir_ = Dir::None;
    bool malice_ = false;
    bool charging_ = false;
    bool spent_ = false;
};

}
