#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "t6club/game/match.hpp"
#include "t6club/base/result.hpp"

namespace T6::assets {

// Every key of [core.options] in the content file starts with this.
inline constexpr std::string_view kKeyPrefix = "t6club-";

// The size of the picture, in pixels; each side is within kMinSide..kMaxSide.
inline constexpr unsigned kMinSide = 320;
inline constexpr unsigned kMaxSide = 1920;

struct Resolution {
    unsigned width = 0;
    unsigned height = 0;
};

// How the picture is laid out: Auto follows the shape of the frame; Portrait and Landscape force that layout and, when the frame has the
// other shape, turn the whole picture a quarter turn counter-clockwise into it (the top of the layout lands on the left of the frame);
// the Flipped ones add a half turn to that (a frame of the same shape is upside down, one of the other shape is turned clockwise instead,
// the top landing on the right), for a device held the other way. Flip is Auto flipped.
enum class Orientation : unsigned char { Auto, Portrait, Landscape, Flip, PortraitFlipped, LandscapeFlipped };

// [limits.sfx]: how hard a shoe must rub the floor (m/s, see Game::friction) to squeak, and how hard for the squeak to be at its loudest.
struct SoundLimits {
    float squeak_min = 0.3f;
    float squeak_full = 4.3f;
};

struct Manifest {
    game::Roster roster;
    // The names of the two people, as written in the content file; nothing shows them yet.
    std::array<std::string, 2> names;
    // [debug] entrypoint: opens straight on a screen while developing; empty plays the normal flow. What it accepts belongs to whoever draws the screens.
    std::string debug;
    // Defaults for the frontend's core options of the same name: a value chosen in the frontend wins.
    // A second human may sit down for 1P vs 2P, and a match over the network may be made; "disabled" greys their cards.
    std::optional<bool> player2;
    std::optional<bool> multiplayer;
    std::optional<Resolution> resolution;
    std::optional<Orientation> orientation;
    SoundLimits sound;
    // One line per key that starts with kKeyPrefix and is not known (a typo), for the caller to log.
    std::vector<std::string> warnings;
};

// "auto", "portrait", "landscape", "flip", "portrait-flip" or "landscape-flip".
std::optional<Orientation> parse_orientation(std::string_view text);

base::Result<Manifest> parse_manifest(std::string_view text);

}
