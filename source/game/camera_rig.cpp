#include "t6club/game/camera_rig.hpp"

#include <algorithm>
#include <cmath>

namespace T6::game {

namespace {

using base::Vec3;

constexpr float kAngleStiffness = 2.4f;
constexpr float kDistanceStiffness = 2.4f;
constexpr float kLensStiffness = 2.4f;
constexpr float kEyeStiffness = 9.0f;
constexpr float kTurn = 2.0f * base::kPi;

constexpr float kReferenceAspect = 16.0f / 9.0f;
constexpr float kMinAspect = 0.25f;
constexpr float kMaxAspect = 4.0f;
constexpr float kMaxFov = 1.9f;
constexpr float kFitMargin = 0.90f;
constexpr float kNearPlane = 0.10f;
constexpr float kEyeNearPlane = 0.05f;
// FirstPerson never looks at something closer than this ahead of the eye, so a ball in the player's hand does not whip the view round.
constexpr float kMinLookAhead = 1.5f;
constexpr float kMaxDt = 0.25f;

// What every orbit style keeps in frame: the table's corners and, at both ends, the area each player covers while playing (about 1.3 m
// to either side, from the table's edge to 3.1 m behind it, measured over long rallies), standing and with a paddle raised.
constexpr float kTableHalfWidth = 0.7625f;
constexpr float kTableHalfLength = 1.37f;
constexpr float kTableTop = 0.76f;
constexpr float kPlayerSide = 1.3f;
constexpr float kPlayerNear = 1.45f;
constexpr float kPlayerFar = 3.1f;
constexpr float kPlayerTop = 1.9f;

constexpr std::array<Vec3, 20> framed_points() {
    std::array<Vec3, 20> points{};
    std::size_t n = 0;
    for (float side : {-1.0f, 1.0f}) {
        for (float end : {-1.0f, 1.0f}) points[n++] = {side * kTableHalfWidth, kTableTop, end * kTableHalfLength};
    }
    for (float end : {-1.0f, 1.0f}) {
        for (float side : {-1.0f, 1.0f}) {
            for (float depth : {kPlayerNear, kPlayerFar}) {
                for (float height : {0.0f, kPlayerTop}) points[n++] = {side * kPlayerSide, height, end * depth};
            }
        }
    }
    return points;
}

constexpr std::array<Vec3, 20> kFramed = framed_points();

// The same direction as `goal` but within half a turn of `from`, so the spring takes the short way round.
float nearest_angle(float from, float goal) { return goal - kTurn * std::round((goal - from) / kTurn); }

bool finite(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

constexpr bool attached(CameraStyle style) { return style == CameraStyle::FirstPerson; }

Vec3 clamped_ball(const CameraPreset& preset, const Vec3& ball) {
    return {base::clamp(ball.x, -preset.reach.x, preset.reach.x), base::clamp(ball.y, 0.0f, preset.reach.y), base::clamp(ball.z, -preset.reach.z, preset.reach.z)};
}

// How far from its focus an orbit camera must be for every framed point to land inside `kFitMargin` of the picture. A point's place on
// the screen across and up does not depend on the distance, only its depth does, so this is exact, not a search.
float fitting_distance(const CameraPreset& preset, float fov, float aspect) {
    const float flat = std::cos(preset.pitch);
    const Vec3 back{std::sin(preset.yaw) * flat, std::sin(preset.pitch), std::cos(preset.yaw) * flat};
    const Vec3 right{std::cos(preset.yaw), 0.0f, -std::sin(preset.yaw)};
    const Vec3 up = right.cross(-back);
    const float half = std::tan(fov * 0.5f) * kFitMargin;
    float needed = 0.0f;
    for (const Vec3& point : kFramed) {
        const Vec3 offset = point - preset.focus;
        const float across = std::fabs(right.dot(offset)) / (half * aspect);
        const float vertical = std::fabs(up.dot(offset)) / half;
        needed = std::max(needed, back.dot(offset) + std::max(across, vertical));
    }
    return needed;
}

float widened(const CameraPreset& preset, float aspect) {
    const float shortfall = std::max(1.0f, kReferenceAspect / aspect);
    return std::min(2.0f * std::atan(std::tan(preset.fov * 0.5f) * std::pow(shortfall, preset.lens_share)), std::max(kMaxFov, preset.fov));
}

}

CameraRig::CameraRig() {
    orbit_.allow_distance(2.0f, 20.0f);
    const CameraPreset& start = kCameraPresets[index_of(style_)];
    orbit_.frame(start.focus, start.yaw, start.pitch, start.distance);
    snap_to_orbit();
    set_aspect(aspect_);
    view_ = orbit_.view();
}

void CameraRig::snap_to_orbit() {
    focus_.snap(orbit_.focus());
    yaw_.snap(orbit_.yaw());
    pitch_.snap(orbit_.pitch());
    distance_.snap(orbit_.distance());
}

void CameraRig::set_aspect(float aspect) {
    const float before = extra_distance_[0];
    aspect_ = std::isfinite(aspect) ? base::clamp(aspect, kMinAspect, kMaxAspect) : kReferenceAspect;
    for (std::size_t i = 0; i < kCameraStyleCount; ++i) {
        const CameraPreset& preset = kCameraPresets[i];
        fov_wanted_[i] = widened(preset, aspect_);
        const bool orbits = !attached(static_cast<CameraStyle>(i)) && static_cast<CameraStyle>(i) != CameraStyle::Free;
        const float reference = fitting_distance(preset, preset.fov, kReferenceAspect);
        extra_distance_[i] = orbits ? std::max(0.0f, fitting_distance(preset, fov_wanted_[i], aspect_) - reference) : 0.0f;
    }
    settle_lens();
    if (style_ == CameraStyle::Free) {
        const float shift = extra_distance_[0] - before;
        orbit_.frame(orbit_.focus(), orbit_.yaw(), orbit_.pitch(), orbit_.distance() + shift);
    } else if (!attached(style_)) {
        distance_.snap(kCameraPresets[index_of(style_)].distance + extra_distance_[index_of(style_)]);
        orbit_.frame(orbit_.focus(), orbit_.yaw(), orbit_.pitch(), distance_.value());
    }
}

void CameraRig::settle_lens() {
    fov_.snap(fov_wanted_[index_of(style_)]);
    near_.snap(attached(style_) ? kEyeNearPlane : kNearPlane);
}

void CameraRig::leave_eye() {
    const Vec3 offset = eye_.value() - look_.value();
    const float length = std::max(offset.length(), 0.5f);
    orbit_.frame(look_.value(), std::atan2(offset.x, offset.z), base::clamp(std::asin(base::clamp(offset.y / length, -1.0f, 1.0f)), -1.4f, 1.4f), length);
    snap_to_orbit();
}

void CameraRig::set_style(CameraStyle style) {
    if (style == style_) return;
    if (attached(style_) && !attached(style)) leave_eye();
    else if (style_ == CameraStyle::Free && style != CameraStyle::Free && !attached(style)) snap_to_orbit();
    if (attached(style) && !attached(style_)) {
        eye_.snap(orbit_.eye());
        look_.snap(orbit_.focus());
    }
    style_ = style;
}

void CameraRig::update_orbit(const CameraPreset& preset, const Vec3& ball, float dt) {
    const Vec3 focus = preset.focus + clamped_ball(preset, ball) * preset.follow;
    const Vec3& at = focus_.update(focus, preset.stiffness, dt);
    const float yaw = yaw_.update(nearest_angle(yaw_.value(), preset.yaw), kAngleStiffness, dt);
    const float pitch = pitch_.update(preset.pitch, kAngleStiffness, dt);
    const float distance = distance_.update(preset.distance + extra_distance_[index_of(style_)], kDistanceStiffness, dt);
    orbit_.frame(at, yaw, pitch, distance);
    view_ = orbit_.view();
}

void CameraRig::update_eye(const CameraPreset& preset, const CameraSubject& subject, float dt) {
    Vec3 look = preset.focus + clamped_ball(preset, subject.ball) * preset.follow;
    look.z = std::max(look.z, subject.eye.z + kMinLookAhead);
    const Vec3& eye = eye_.update(subject.eye, kEyeStiffness, dt);
    const Vec3& at = look_.update(look, preset.stiffness, dt);
    if ((at - eye).length() > 1e-3f) view_ = base::Mat4::look_at(eye, at, {0.0f, 1.0f, 0.0f});
}

void CameraRig::update(const CameraDrive& drive, const CameraSubject& subject, float dt) {
    if (!std::isfinite(dt) || dt < 0.0f) dt = 0.0f;
    dt = std::min(dt, kMaxDt);
    if (finite(subject.ball)) last_ball_ = subject.ball;
    if (finite(subject.eye)) last_eye_ = subject.eye;
    const CameraSubject safe{last_ball_, last_eye_};

    fov_.update(fov_wanted_[index_of(style_)], kLensStiffness, dt);
    near_.update(attached(style_) ? kEyeNearPlane : kNearPlane, kLensStiffness, dt);

    if (style_ == CameraStyle::Free) {
        orbit_.steer(drive.orbit, drive.tilt, drive.zoom, dt);
        view_ = orbit_.view();
        return;
    }
    const CameraPreset& preset = kCameraPresets[index_of(style_)];
    if (attached(style_)) update_eye(preset, safe, dt);
    else update_orbit(preset, safe.ball, dt);
}

}
