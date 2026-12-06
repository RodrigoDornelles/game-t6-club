#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "t6club/game/shot.hpp"

namespace T6::game {

// Left and right are the player's own, as seen from behind them; up is toward the net, down toward themselves.
enum class Dir : std::uint8_t { None, Up, Down, Left, Right };

// Where a move sends the ball: Balanced follows the incoming ball's side, Left and Right pick the corner, Wide the far corner
// away from the opponent, Deep the end of the table, Short and Net die early, Hardest is whatever the opponent can reach least.
enum class Aim : std::uint8_t { Balanced, Left, Right, Wide, Deep, Short, Net, Hardest };

// Far: the ball is not close yet, Near: a stroke can be started, Busy: a stroke is already on its way.
enum class Window : std::uint8_t { Far, Near, Busy };

// Which button played it: the action button (the only one on a remote, also on a joystick), the joystick's light-stroke button, or its
// block button.
enum class Key : std::uint8_t { Action, Light, Block };

// What the player did: a direction held while the button is tapped `taps` times, or held down and released.
struct Chord {
    Dir dir = Dir::None;
    std::uint8_t taps = 1;
    bool hold = false;
    Key key = Key::Action;

    constexpr bool operator==(const Chord&) const = default;
};

constexpr Chord taps(std::uint8_t count, Dir dir = Dir::None) { return {dir, count, false}; }
constexpr Chord hold(Dir dir = Dir::None) { return {dir, 1, true}; }
constexpr Chord light(Dir dir) { return {dir, 1, false, Key::Light}; }
constexpr Chord block_key() { return {Dir::Down, 1, false, Key::Block}; }

// One stroke of the game. The first block says how the ball leaves the paddle (speed scales the flight time, so below 1 is
// faster; swing scales the time from the press to the contact; difficulty narrows the timing window), the second what playing it does
// to the player: aggression, fairplay and antigame are added to their meters, balance and slow are penalties on movement, and taste is how
// often a bot reaches for it before its mood is counted.
struct Move {
    const char* name;
    Chord chord;
    Spin spin;
    Aim aim;
    float speed;
    float spin_gain;
    float swing;
    float difficulty;
    float aggression;
    float fairplay;
    float antigame;
    float balance;
    float slow;
    float taste;
    bool dead = false;
};

// Every number the game needs about a stroke lives in this table; adding a stroke is adding a line.
inline constexpr std::array kMoves{
    Move{"push", taps(1), Spin::Topspin, Aim::Balanced, 1.12f, 0.60f, 0.78f, 0.10f, 0.00f, 0.04f, 0.00f, 0.02f, 0.00f, 1.6f},
    Move{"power", hold(), Spin::Topspin, Aim::Balanced, 0.82f, 1.25f, 1.00f, 0.35f, 0.12f, 0.00f, 0.00f, 0.22f, 0.10f, 1.0f},
    Move{"snap", taps(2), Spin::Topspin, Aim::Balanced, 0.76f, 1.00f, 0.84f, 0.40f, 0.10f, 0.00f, 0.00f, 0.12f, 0.00f, 1.0f},
    Move{"killer", taps(3), Spin::Topspin, Aim::Hardest, 0.78f, 1.00f, 1.10f, 0.70f, 0.15f, -0.20f, 0.30f, 0.18f, 0.35f, 0.5f},
    Move{"angle left", taps(1, Dir::Left), Spin::Topspin, Aim::Left, 0.90f, 1.10f, 0.95f, 0.30f, 0.05f, 0.00f, 0.02f, 0.08f, 0.00f, 0.7f},
    Move{"angle right", taps(1, Dir::Right), Spin::Topspin, Aim::Right, 0.90f, 1.10f, 0.95f, 0.30f, 0.05f, 0.00f, 0.02f, 0.08f, 0.00f, 0.7f},
    Move{"counter", taps(1, Dir::Up), Spin::Topspin, Aim::Wide, 0.72f, 0.70f, 0.70f, 0.55f, 0.18f, 0.00f, 0.05f, 0.20f, 0.10f, 0.5f},
    Move{"block", taps(1, Dir::Down), Spin::Backspin, Aim::Short, 1.00f, 0.50f, 0.70f, 0.20f, -0.15f, 0.15f, 0.00f, 0.00f, 0.00f, 0.6f, true},
    Move{"drop", taps(2, Dir::Down), Spin::Backspin, Aim::Net, 0.85f, 0.80f, 0.90f, 0.85f, -0.05f, -0.35f, 0.45f, 0.05f, 0.30f, 0.5f, true},
    Move{"rocket", taps(2, Dir::Up), Spin::Topspin, Aim::Deep, 0.70f, 0.80f, 0.80f, 0.60f, 0.20f, -0.05f, 0.10f, 0.25f, 0.15f, 0.5f},
    Move{"curl left", taps(2, Dir::Left), Spin::Sidespin, Aim::Left, 1.00f, 1.80f, 0.90f, 0.40f, 0.04f, 0.02f, 0.02f, 0.15f, 0.00f, 0.4f},
    Move{"curl right", taps(2, Dir::Right), Spin::Sidespin, Aim::Right, 1.00f, 1.80f, 0.90f, 0.40f, 0.04f, 0.02f, 0.02f, 0.15f, 0.00f, 0.4f},
    Move{"slice left", light(Dir::Left), Spin::Sidespin, Aim::Left, 1.08f, 1.40f, 0.80f, 0.20f, 0.00f, 0.03f, 0.00f, 0.04f, 0.00f, 0.5f},
    Move{"slice right", light(Dir::Right), Spin::Sidespin, Aim::Right, 1.08f, 1.40f, 0.80f, 0.20f, 0.00f, 0.03f, 0.00f, 0.04f, 0.00f, 0.5f},
    Move{"pest", block_key(), Spin::Backspin, Aim::Wide, 0.95f, 0.90f, 0.70f, 0.55f, -0.10f, -0.25f, 0.35f, 0.04f, 0.25f, 0.4f, true},
};

inline constexpr std::size_t kMoveCount = kMoves.size();

// A chord that has no stroke of its own falls back to the same count or hold without the direction, then to the action button's.
constexpr std::size_t move_for(Chord chord) {
    for (int pass = 0; pass < 3; ++pass) {
        for (std::size_t i = 0; i < kMoves.size(); ++i) {
            if (kMoves[i].chord == chord) return i;
        }
        if (pass == 0) chord.dir = Dir::None;
        else chord.key = Key::Action;
    }
    return 0;
}

constexpr bool dirty(const Move& move) { return move.antigame > 0.1f; }

}
