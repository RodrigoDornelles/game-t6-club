#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "t6club/base/math.hpp"

namespace T6::game {

// FirstPerson and Overhead come after Free so that a table indexed by the older styles keeps its meaning.
enum class CameraStyle : std::uint8_t { Broadcast, Behind, Side, Court, Free, FirstPerson, Overhead };

inline constexpr std::size_t kCameraStyleCount = 7;

inline constexpr std::array<CameraStyle, kCameraStyleCount> kCameraStyles{CameraStyle::Broadcast, CameraStyle::Behind,      CameraStyle::Side,
                                                                           CameraStyle::Court,     CameraStyle::Free,        CameraStyle::FirstPerson,
                                                                           CameraStyle::Overhead};

constexpr std::size_t index_of(CameraStyle style) { return static_cast<std::size_t>(style); }

constexpr CameraStyle next(CameraStyle style) { return kCameraStyles[(index_of(style) + 1) % kCameraStyles.size()]; }

constexpr std::string_view name_of(CameraStyle style) {
    constexpr std::array<std::string_view, kCameraStyleCount> names{"broadcast", "behind", "side", "court", "free", "first person", "overhead"};
    return names[index_of(style)];
}

// An orbit pose around a focus; `follow` is how much of the ball's position, per axis, the focus takes on top of `focus` (the ball is
// first clamped to +-`reach` around the table's middle, so a ball flying off never drags the view). `stiffness` is how fast the focus
// follows (1/s). `fov` is the vertical field of view at the reference aspect; `lens_share` is how much of a narrower screen's lost width
// is won back by widening the fov (1: all of it, for an eye that cannot back away) instead of backing the camera off (0).
// FirstPerson is not an orbit: its eye is the Home player's head, `focus` is where it looks when the ball is on the table's middle,
// `follow` how much the ball pulls the look-at, and yaw, pitch and distance are unused.
struct CameraPreset {
    base::Vec3 focus;
    base::Vec3 follow;
    base::Vec3 reach;
    float yaw;
    float pitch;
    float distance;
    float stiffness;
    float fov;
    float lens_share;
};

// Home stands at -Z facing +Z, so a yaw of pi puts the eye behind Home and -pi/2 puts it on the -X side with Home to the left.
// Free is not a pose: it keeps whatever the camera is at and is steered by the sticks (its row is the starting view).
inline constexpr std::array<CameraPreset, kCameraStyleCount> kCameraPresets{{
    {{0.0f, 0.95f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.6f}, 0.55f, 0.34f, 7.6f, 3.0f, 0.80f, 0.0f},
    {{0.0f, 0.60f, 0.0f}, {0.30f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.6f}, base::kPi, 0.22f, 6.5f, 3.0f, 0.80f, 0.0f},
    {{0.0f, 0.80f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.6f}, -0.5f * base::kPi, 0.08f, 6.6f, 3.0f, 0.80f, 0.0f},
    {{0.0f, 0.76f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.6f}, -0.5f * base::kPi, 0.85f, 6.5f, 3.0f, 0.80f, 0.0f},
    {{0.0f, 0.95f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.6f}, 0.55f, 0.34f, 7.6f, 3.0f, 0.80f, 0.0f},
    {{0.0f, 0.30f, 1.2f}, {0.55f, 0.50f, 0.55f}, {1.2f, 1.2f, 2.0f}, 0.0f, 0.0f, 0.0f, 3.0f, 0.95f, 1.0f},
    {{0.0f, 0.30f, 0.0f}, {0.45f, 0.0f, 0.40f}, {1.0f, 1.0f, 1.4f}, base::kPi, 0.85f, 7.8f, 1.3f, 1.00f, 0.0f},
}};

}
