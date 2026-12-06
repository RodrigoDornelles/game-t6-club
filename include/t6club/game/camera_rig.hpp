#pragma once

#include <array>

#include "t6club/base/math.hpp"
#include "t6club/game/behavior/damped.hpp"
#include "t6club/game/camera_style.hpp"
#include "t6club/game/orbit_camera.hpp"

namespace T6::game {

struct CameraDrive {
    float orbit = 0.0f;
    float tilt = 0.0f;
    float zoom = 0.0f;
};

// What the camera follows: the ball, and where the Home player's eyes are (FirstPerson sits there).
struct CameraSubject {
    base::Vec3 ball;
    base::Vec3 eye;
};

// One camera that either glides to a preset's orbit pose (every component through Damped, so a change of style or a moving focus never
// shows a step), sits at the Home player's eyes (FirstPerson, eye and look-at damped) or, in Free, is steered by the sticks from
// wherever it is. Whatever the screen's shape, the orbit styles back off (and FirstPerson widens its lens) until the table and both
// players are framed.
class CameraRig {
public:
    CameraRig();

    void set_style(CameraStyle style);
    CameraStyle style() const { return style_; }
    // Width over height of the picture; a call snaps the lens and the distance of the current style, since the frame itself just changed.
    void set_aspect(float aspect);
    float aspect() const { return aspect_; }

    void update(const CameraDrive& drive, const CameraSubject& subject, float dt);
    const base::Mat4& view() const { return view_; }
    float fov() const { return fov_.value(); }
    float near_plane() const { return near_.value(); }

private:
    void snap_to_orbit();
    void settle_lens();
    void update_orbit(const CameraPreset& preset, const base::Vec3& ball, float dt);
    void update_eye(const CameraPreset& preset, const CameraSubject& subject, float dt);
    void leave_eye();

    OrbitCamera orbit_;
    CameraStyle style_ = CameraStyle::Broadcast;
    float aspect_ = 16.0f / 9.0f;
    Damped<base::Vec3> focus_;
    Damped<float> yaw_;
    Damped<float> pitch_;
    Damped<float> distance_;
    Damped<base::Vec3> eye_;
    Damped<base::Vec3> look_;
    Damped<float> fov_;
    Damped<float> near_;
    std::array<float, kCameraStyleCount> extra_distance_{};
    std::array<float, kCameraStyleCount> fov_wanted_{};
    base::Vec3 last_ball_;
    base::Vec3 last_eye_{0.0f, 1.5f, -2.6f};
    base::Mat4 view_;
};

}
