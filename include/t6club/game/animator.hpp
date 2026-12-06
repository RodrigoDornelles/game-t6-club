#pragma once

#include "t6club/game/behavior/damped.hpp"
#include "t6club/game/behavior/footwork.hpp"
#include "t6club/game/behavior/groove.hpp"
#include "t6club/game/behavior/hop.hpp"
#include "t6club/game/behavior/jiggle.hpp"
#include "t6club/game/behavior/skirt.hpp"
#include "t6club/game/behavior/stamina.hpp"
#include "t6club/game/behavior/stroke.hpp"
#include "t6club/game/behavior/temperament.hpp"
#include "t6club/game/court.hpp"
#include "t6club/game/pose.hpp"
#include "t6club/game/proportions.hpp"
#include "t6club/game/rally.hpp"
#include "t6club/game/side.hpp"
#include "t6club/base/math.hpp"

namespace T6::game {

// One player's cosmetic body: where it stands, how it breathes and tires, and the stroke it plays for each incoming ball.
// Nothing here feeds back into the rules, so it can differ between peers without anyone noticing.
class Animator {
public:
    Animator(Side side, const Court& court) : side_{side}, court_{court} {}

    void update(const Skeleton& skeleton, const Rig& rig, const Rally& rally, const Proportions& shape, float dt);

    base::Mat4 placement() const;
    // Where the feet are centred on the floor, in the world.
    base::Vec3 body() const;
    // How fast a shoe is rubbing the floor, m/s.
    float friction() const { return footwork_.friction(); }
    const Pose& pose() const { return pose_; }
    const SkirtShape& skirt() const { return skirt_.shape(); }
    bool wearing_skirt() const { return skirt_on_; }
    void bounce(bool on) { bounce_ = on; }
    void wear_skirt(bool on) {
        if (on && !skirt_on_) skirt_.reset();
        skirt_on_ = on;
    }

private:
    struct Play {
        Hand hand = Hand::Forehand;
        Spin spin = Spin::Topspin;
        bool misses = false;
        float short_by = 0.0f;
        base::Vec3 contact;
        float offset = 0.0f;
        float deep = 0.0f;
    };

    base::Vec3 to_local(base::Vec3 world) const;
    float side_x() const { return side_ == Side::Home ? 1.0f : -1.0f; }
    float forward_z() const { return side_ == Side::Home ? 1.0f : -1.0f; }

    StrokeKey key_for(const Play& play, float tau, float loaded = 0.0f) const;
    float facing() const { return facing_yaw(side_) + turn_; }
    void begin_play(const Rally& rally);
    void move(const Rally& rally, bool receiving, bool resting, bool airborne, float sure, float dt);

    Side side_;
    Court court_;
    Stamina stamina_;
    Footwork footwork_;

    float x_ = 0.0f;
    float advance_ = 0.0f;
    float velocity_x_ = 0.0f;
    float velocity_advance_ = 0.0f;
    float lateral_cap_ = 0.0f;
    float forward_cap_ = 0.0f;

    Play play_;
    Play previous_play_;
    float tau_ = 10.0f;
    float previous_tau_ = 10.0f;
    float switch_time_ = 10.0f;
    bool was_receiving_ = false;

    Damped<float> low_{0.0f};
    Damped<float> lunge_blend_{0.0f};
    Damped<float> head_roll_lag_{0.0f};
    Damped<float> head_pitch_lag_{0.0f};
    std::array<Damped<float>, 2> heel_;
    Damped<float> charge_{0.0f};
    Damped<float> heft_{0.0f};
    Damped<float> decided_{0.0f};
    float reached_ = 0.0f;
    float failed_ = 0.0f;
    float since_play_ = 0.0f;
    Damped<float> accel_x_{0.0f};
    Damped<float> accel_z_{0.0f};
    float last_velocity_x_ = 0.0f;
    float last_velocity_advance_ = 0.0f;
    unsigned seen_jumps_ = 0;
    unsigned split_shot_ = ~0u;
    Hop hopper_;
    Hop::Sample hop_sample_;
    Damped<float> aggression_{0.5f};
    Damped<float> closeness_{0.5f};
    Style style_ = style_for({});
    float urgency_ = 0.0f;
    float span_ = 0.0f;
    float anticipation_ = 0.0f;
    float roll_ = 0.0f;
    float rest_blend_ = 0.0f;
    float flip_ = 0.0f;
    float sway_ = 0.0f;
    float clock_ = 0.0f;
    float turn_ = 0.0f;
    float goal_x_ = 0.0f;
    float goal_advance_ = 0.0f;
    float lunge_ = 0.0f;
    bool swung_ = false;
    float swing_time_ = 0.0f;
    float loaded_ = 0.0f;
    float rushed_ = 0.0f;
    float flinch_ = 0.0f;
    unsigned seen_events_ = 0;
    SpringPoint left_hand_;
    bool started_ = false;
    base::Vec3 gaze_;
    base::Vec3 gaze_dir_{0.0f, 0.0f, 1.0f};
    base::Vec3 gaze_vel_;
    base::Vec3 focus_;
    Damped<base::Vec3> hand_;
    DampedTurn paddle_turn_;
    Damped<float> torso_yaw_, torso_pitch_, torso_roll_, hips_yaw_, stretch_;
    Damped<base::Vec3> elbow_pole_, free_hand_;
    Posture posture_;
    Pose pose_;

    Skirt skirt_;
    bool skirt_on_ = false;
    base::Vec3 last_body_;
    float last_facing_ = 0.0f;
    std::array<SpringPoint, 4> soft_;
    bool bounce_ = true;
    base::Vec3 chest_acceleration_;
    base::Vec3 pelvis_acceleration_;
    std::array<base::Vec3, 3> chest_history_;
    std::array<base::Vec3, 3> pelvis_history_;
    int history_ = 0;
};

}
