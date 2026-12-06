#include "t6club/game/behavior/stroke.hpp"

#include <algorithm>
#include <cmath>

namespace T6::game {

namespace {

using base::Vec3;

struct Style {
    StrokeKey backswing;
    StrokeKey contact;
    StrokeKey follow;
    float lead;
    float load;
    float follow_time;
    float recover;
    float power;
};

float lerp(float a, float b, float t) { return a + (b - a) * t; }
Vec3 lerp(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
float smooth(float u) { return u * u * (3.0f - 2.0f * u); }
float phase(float value, float from, float to) { return std::clamp((value - from) / (to - from), 0.0f, 1.0f); }

//                       paddle                  yaw     pitch   t.yaw   t.pitch crouch  shift   left hand
constexpr StrokeKey kReady{{-0.26f, 1.12f, 0.30f}, 0.00f, 0.15f, 0.00f, 0.00f, 0.00f, 0.00f, {0.28f, 1.05f, 0.20f}};

// Topspin: the paddle starts low behind the hip, closed, and brushes up and forward through the ball.
constexpr Style kForehandTopspin{
    {{-0.40f, 0.72f, -0.16f}, -0.30f, -0.40f, -0.80f, 0.12f, 0.10f, -0.07f, {0.34f, 1.08f, 0.20f}},
    {{}, 0.00f, -0.18f, 0.10f, 0.10f, 0.06f, 0.00f, {0.32f, 1.02f, 0.10f}},
    {{-0.04f, 1.40f, 0.52f}, 0.60f, 0.20f, 0.85f, 0.08f, -0.03f, 0.07f, {0.20f, 0.92f, -0.08f}},
    0.75f, 0.34f, 0.15f, 0.55f, 3.0f};

// Backspin: the paddle starts high with the face open and cuts down through the ball, then glides.
constexpr Style kForehandBackspin{
    {{-0.30f, 1.46f, 0.04f}, -0.15f, 0.80f, -0.35f, 0.02f, 0.02f, -0.03f, {0.30f, 1.15f, 0.22f}},
    {{}, 0.05f, 0.70f, 0.00f, 0.08f, 0.07f, 0.00f, {0.28f, 1.08f, 0.20f}},
    {{-0.10f, 0.90f, 0.52f}, 0.20f, 0.95f, 0.20f, 0.14f, 0.06f, 0.03f, {0.26f, 1.00f, 0.12f}},
    0.70f, 0.32f, 0.26f, 0.50f, 2.0f};

// Sidespin: the paddle sweeps across the ball from the middle outward.
constexpr Style kForehandSidespin{
    {{-0.02f, 1.14f, 0.34f}, 0.45f, 0.05f, 0.30f, 0.08f, 0.04f, 0.03f, {0.30f, 1.10f, 0.20f}},
    {{}, 0.00f, 0.00f, -0.10f, 0.08f, 0.05f, 0.00f, {0.32f, 1.05f, 0.14f}},
    {{-0.58f, 1.12f, 0.30f}, -0.55f, 0.00f, -0.40f, 0.06f, 0.04f, -0.04f, {0.34f, 1.05f, 0.10f}},
    0.70f, 0.30f, 0.16f, 0.50f, 2.4f};

constexpr Style kBackhandTopspin{
    {{0.12f, 0.80f, 0.18f}, 0.30f, -0.35f, 0.50f, 0.12f, 0.08f, 0.05f, {0.38f, 1.12f, 0.08f}},
    {{}, 0.00f, -0.15f, 0.00f, 0.10f, 0.05f, 0.00f, {0.40f, 1.10f, 0.10f}},
    {{-0.22f, 1.36f, 0.50f}, -0.50f, 0.20f, -0.40f, 0.08f, -0.02f, -0.03f, {0.42f, 1.05f, -0.05f}},
    0.72f, 0.32f, 0.14f, 0.55f, 3.0f};

constexpr Style kBackhandBackspin{
    {{0.10f, 1.18f, 0.28f}, 0.20f, 0.55f, 0.15f, 0.04f, 0.03f, 0.02f, {0.38f, 1.12f, 0.12f}},
    {{}, 0.00f, 0.60f, 0.00f, 0.08f, 0.06f, 0.00f, {0.38f, 1.08f, 0.14f}},
    {{-0.06f, 0.96f, 0.50f}, -0.15f, 0.80f, -0.15f, 0.12f, 0.05f, -0.02f, {0.36f, 1.02f, 0.10f}},
    0.65f, 0.28f, 0.20f, 0.50f, 2.0f};

constexpr Style kBackhandSidespin{
    {{0.22f, 1.12f, 0.26f}, 0.45f, 0.05f, 0.35f, 0.08f, 0.04f, 0.04f, {0.40f, 1.10f, 0.10f}},
    {{}, 0.00f, 0.00f, 0.00f, 0.08f, 0.05f, 0.00f, {0.40f, 1.08f, 0.12f}},
    {{-0.30f, 1.12f, 0.30f}, -0.50f, 0.00f, -0.30f, 0.06f, 0.04f, -0.04f, {0.40f, 1.05f, 0.05f}},
    0.70f, 0.30f, 0.16f, 0.50f, 2.4f};

const Style& style_of(Hand hand, Spin spin) {
    if (hand == Hand::Forehand) {
        return spin == Spin::Topspin ? kForehandTopspin : spin == Spin::Backspin ? kForehandBackspin : kForehandSidespin;
    }
    return spin == Spin::Topspin ? kBackhandTopspin : spin == Spin::Backspin ? kBackhandBackspin : kBackhandSidespin;
}

}

StrokeKey blend(const StrokeKey& a, const StrokeKey& b, float t) {
    return {lerp(a.paddle, b.paddle, t), lerp(a.paddle_yaw, b.paddle_yaw, t), lerp(a.paddle_pitch, b.paddle_pitch, t), lerp(a.torso_yaw, b.torso_yaw, t),
            lerp(a.torso_pitch, b.torso_pitch, t), lerp(a.crouch, b.crouch, t), lerp(a.shift, b.shift, t), lerp(a.left_hand, b.left_hand, t)};
}

StrokeKey ready_key() { return kReady; }

StrokeKey rest_key(float fatigue) {
    constexpr StrokeKey relaxed{{-0.22f, 0.95f, 0.26f}, 0.00f, 0.30f, 0.00f, 0.00f, -0.04f, 0.00f, {0.24f, 0.90f, 0.10f}};
    constexpr StrokeKey winded{{-0.20f, 0.58f, 0.14f}, 0.05f, -2.60f, 0.00f, 0.55f, 0.10f, 0.00f, {0.15f, 0.50f, 0.20f}};
    return blend(relaxed, winded, smooth(phase(fatigue, 0.30f, 0.65f)));
}

float contact_side(Hand hand) { return hand == Hand::Forehand ? -0.30f : 0.10f; }
float contact_ahead() { return 0.35f; }

StrokeKey stroke_key(Hand hand, Spin spin, float tau, Vec3 contact, float loaded, float deep) {
    const Style& style = style_of(hand, spin);
    StrokeKey back = style.backswing;
    const Vec3 low = hand == Hand::Forehand ? Vec3{std::min(contact.x, -0.30f) - 0.06f, std::min(contact.y - 0.30f, 0.50f), std::min(contact.z - 0.30f, -0.30f)}
                                             : Vec3{0.30f, std::min(contact.y - 0.25f, 0.55f), std::max(contact.z - 0.15f, 0.15f)};
    back.paddle = lerp(back.paddle, low, deep);
    back.torso_yaw *= 1.0f - 0.6f * deep;
    StrokeKey at_contact = style.contact;
    at_contact.paddle = contact;

    const StrokeKey waiting = blend(kReady, back, loaded);
    if (tau < -style.lead) return waiting;
    if (tau < -style.load) return blend(waiting, back, smooth(phase(tau, -style.lead, -style.load)));
    if (tau < 0.0f) return blend(back, at_contact, std::pow(phase(tau, -style.load, 0.0f), style.power));

    if (tau < style.follow_time) return blend(at_contact, style.follow, 1.0f - std::pow(1.0f - phase(tau, 0.0f, style.follow_time), 2.0f));
    return blend(style.follow, kReady, smooth(phase(tau, style.follow_time, style.follow_time + style.recover)));
}

float stroke_effort(Hand hand, Spin spin) {
    const float base = spin == Spin::Topspin ? 0.060f : spin == Spin::Sidespin ? 0.040f : 0.025f;
    return base * (hand == Hand::Backhand ? 0.9f : 1.0f);
}

}
