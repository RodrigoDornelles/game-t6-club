#include "game/camera_rig.hpp"

#include <cmath>

namespace pingping::game {

namespace {

constexpr float kFocusStiffness = 3.0f;
constexpr float kAngleStiffness = 2.4f;
constexpr float kDistanceStiffness = 2.4f;
constexpr float kTurn = 2.0f * base::kPi;

// The same direction as `goal` but within half a turn of `from`, so the spring takes the short way round.
float nearest_angle(float from, float goal) { return goal - kTurn * std::round((goal - from) / kTurn); }

}

CameraRig::CameraRig() {
    const CameraPreset& start = kCameraPresets[index_of(style_)];
    orbit_.frame(start.focus, start.yaw, start.pitch, start.distance);
    snap_to_orbit();
}

void CameraRig::snap_to_orbit() {
    focus_.snap(orbit_.focus());
    yaw_.snap(orbit_.yaw());
    pitch_.snap(orbit_.pitch());
    distance_.snap(orbit_.distance());
}

void CameraRig::set_style(CameraStyle style) {
    if (style_ == CameraStyle::Free && style != CameraStyle::Free) snap_to_orbit();
    style_ = style;
}

void CameraRig::update(const CameraDrive& drive, const base::Vec3& ball, float dt) {
    if (style_ == CameraStyle::Free) {
        orbit_.steer(drive.orbit, drive.tilt, drive.zoom, dt);
        return;
    }
    const CameraPreset& preset = kCameraPresets[index_of(style_)];
    const base::Vec3 focus = preset.focus + ball * preset.follow;
    const base::Vec3& at = focus_.update(focus, kFocusStiffness, dt);
    const float yaw = yaw_.update(nearest_angle(yaw_.value(), preset.yaw), kAngleStiffness, dt);
    const float pitch = pitch_.update(preset.pitch, kAngleStiffness, dt);
    const float distance = distance_.update(preset.distance, kDistanceStiffness, dt);
    orbit_.frame(at, yaw, pitch, distance);
}

}
