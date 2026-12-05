#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "base/math.hpp"

namespace pingping::game {

enum class CameraStyle : std::uint8_t { Broadcast, Behind, Side, Court, Free };

inline constexpr std::array<CameraStyle, 5> kCameraStyles{CameraStyle::Broadcast, CameraStyle::Behind, CameraStyle::Side, CameraStyle::Court, CameraStyle::Free};

constexpr std::size_t index_of(CameraStyle style) { return static_cast<std::size_t>(style); }

constexpr CameraStyle next(CameraStyle style) { return kCameraStyles[(index_of(style) + 1) % kCameraStyles.size()]; }

constexpr std::string_view name_of(CameraStyle style) {
    constexpr std::array<std::string_view, 5> names{"broadcast", "behind", "side", "court", "free"};
    return names[index_of(style)];
}

// An orbit pose around a focus; `follow` is how much of the ball's position, per axis, the focus takes on top of `focus`.
struct CameraPreset {
    base::Vec3 focus;
    base::Vec3 follow;
    float yaw;
    float pitch;
    float distance;
};

// Home stands at -Z facing +Z, so a yaw of pi puts the eye behind Home and -pi/2 puts it on the -X side with Home to the left.
// Free is not a pose: it keeps whatever the camera is at and is steered by the sticks (its row is the starting view).
inline constexpr std::array<CameraPreset, 5> kCameraPresets{{
    {{0.0f, 0.95f, 0.0f}, {0.0f, 0.0f, 0.0f}, 0.55f, 0.34f, 7.6f},
    {{0.0f, 0.60f, 0.0f}, {0.30f, 0.0f, 0.0f}, base::kPi, 0.22f, 6.5f},
    {{0.0f, 0.80f, 0.0f}, {0.0f, 0.0f, 0.0f}, -0.5f * base::kPi, 0.08f, 6.6f},
    {{0.0f, 0.76f, 0.0f}, {0.0f, 0.0f, 0.0f}, -0.5f * base::kPi, 0.85f, 6.5f},
    {{0.0f, 0.95f, 0.0f}, {0.0f, 0.0f, 0.0f}, 0.55f, 0.34f, 7.6f},
}};

}
