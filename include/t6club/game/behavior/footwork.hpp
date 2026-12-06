#pragma once

#include <array>

#include "t6club/base/math.hpp"

namespace T6::game {

// Plants each foot in the world and decides when and how to take it somewhere else. A planted foot never slides.
// Sideways, the foot on the side of travel reaches out and plants first and only then is the other brought in, dragged along
// the floor on its edge; backwards it is short quick steps; forwards a high stamping march that jolts the body when it lands.
class Footwork {
public:
    struct Foot {
        base::Vec3 position;
        float yaw = 0.0f;
        float roll = 0.0f;
    };

    // In the air (`grounded` false) no step starts and both feet travel with the body, easing toward the stance they will land in, so a
    // jump never lands with the feet slid together; only afterwards may one foot slide while the other carries the weight.
    // With urgency the reaching step gets long enough to straighten the push leg and the landing is a firm stomp. `goal` is where the
    // body is heading and `lunge` (0..1) says the trip is long: then the leading foot does not shuffle along with the body but
    // goes all the way to the end in one long step, and only the far trailing foot is dragged after it.
    void update(base::Vec3 body, base::Vec3 velocity, float facing, float half_stance, float urgency, base::Vec3 goal, float lunge, bool grounded, float dt);

    // Position is in the world, yaw and roll in the character's own frame.
    const Foot& foot(int index) const { return output_[static_cast<std::size_t>(index)]; }

    // 1 right after a hard landing, fading out.
    float landing() const { return landing_; }

    // How fast a shoe is being dragged or slid over the floor right now (m/s, the faster of the two); zero while both feet are lifted or planted.
    float friction() const { return friction_; }


private:
    struct Step {
        base::Vec3 planted;
        base::Vec3 from;
        base::Vec3 to;
        float planted_yaw = 0.0f;
        float from_yaw = 0.0f;
        float to_yaw = 0.0f;
        float progress = 1.0f;
        float duration = 0.1f;
        float lift = 0.0f;
        float edge = 0.0f;
        bool swinging = false;
        bool march = false;
        bool drag = false;
        bool hard = false;
    };

    std::array<Step, 2> feet_;
    std::array<Foot, 2> output_;
    float landing_ = 0.0f;
    float friction_ = 0.0f;
    base::Vec3 last_body_;
    float last_facing_ = 0.0f;
    bool started_ = false;
};

}
