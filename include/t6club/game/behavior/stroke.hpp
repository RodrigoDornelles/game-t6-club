#pragma once

#include "t6club/game/shot.hpp"
#include "t6club/base/math.hpp"

namespace T6::game {

// For a right-handed player: the forehand is played on the right of the body with the palm side forward,
// the backhand on the left with the back of the hand forward (the paddle turns over, the black rubber hits).
enum class Hand : std::uint8_t { Forehand, Backhand };

// A moment of a stroke, in meters in the character's space (+X left, +Z forward), radians.
struct StrokeKey {
    base::Vec3 paddle;
    float paddle_yaw = 0.0f;
    float paddle_pitch = 0.0f;
    float torso_yaw = 0.0f;
    float torso_pitch = 0.0f;
    float crouch = 0.0f;
    float shift = 0.0f;
    base::Vec3 left_hand;
};

StrokeKey blend(const StrokeKey& a, const StrokeKey& b, float t);

StrokeKey ready_key();

// Between points: paddle low and relaxed while fresh, bent over with a hand on the knee once winded.
StrokeKey rest_key(float fatigue);

// Where the body wants the ball relative to itself, sideways and in front.
float contact_side(Hand hand);
float contact_ahead();

// tau is seconds from contact, negative while the ball is coming. The whole stroke is a function of it:
// wind-up, a slow load, an explosive acceleration into the ball, a follow-through and the recovery.
// `loaded` (0..1) is how far the player has already turned side-on and drawn the paddle back while waiting for a slow ball.
// `deep` (0..1) is how far behind the body the ball is: the forehand's backswing then goes low behind the hip, the backhand's stays in front.
StrokeKey stroke_key(Hand hand, Spin spin, float tau, base::Vec3 contact, float loaded = 0.0f, float deep = 0.0f);

// Effort a stroke costs.
float stroke_effort(Hand hand, Spin spin);

}
