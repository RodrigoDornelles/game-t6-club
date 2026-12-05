#pragma once

#include "base/math.hpp"
#include "game/behavior/damped.hpp"
#include "game/camera_style.hpp"
#include "game/orbit_camera.hpp"

namespace pingping::game {

struct CameraDrive {
    float orbit = 0.0f;
    float tilt = 0.0f;
    float zoom = 0.0f;
};

// One orbit camera that either glides to a preset's pose (every component through Damped, so a change of style or a moving focus never
// shows a step) or, in Free, is steered by the sticks from wherever it is.
class CameraRig {
public:
    CameraRig();

    void set_style(CameraStyle style);
    CameraStyle style() const { return style_; }

    void update(const CameraDrive& drive, const base::Vec3& ball, float dt);
    base::Mat4 view() const { return orbit_.view(); }

private:
    void snap_to_orbit();

    OrbitCamera orbit_;
    CameraStyle style_ = CameraStyle::Broadcast;
    Damped<base::Vec3> focus_;
    Damped<float> yaw_;
    Damped<float> pitch_;
    Damped<float> distance_;
};

}
