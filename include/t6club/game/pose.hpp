#pragma once

#include <array>
#include <optional>

#include "t6club/game/skeleton.hpp"
#include "t6club/base/math.hpp"

namespace T6::game {

enum Limb : int { kLeft = 0, kRight = 1 };

struct Rig {
    struct Arm {
        int shoulder;
        int upper;
        int fore;
        int hand;
    };
    struct Leg {
        int upper;
        int lower;
        int foot;
    };
    struct Fingers {
        std::array<int, 3> index;
        std::array<int, 2> thumb;
    };

    int hips;
    int spine;
    int chest;
    int upper_chest;
    int neck;
    int head;
    std::array<Arm, 2> arms;
    std::array<Leg, 2> legs;
    std::array<Fingers, 2> fingers;

    // Joints without bones, moved by springs: bust left/right, glute left/right, and the joint whose skin each one rides on.
    // -1 when the character has none.
    std::array<int, 4> soft{-1, -1, -1, -1};
    std::array<int, 4> soft_parent{-1, -1, -1, -1};
};

std::optional<Rig> find_rig(const Skeleton& skeleton);

struct Reach {
    base::Vec3 target;
    base::Vec3 pole;
};

// Everything is in the character's own space (one unit tall, +Z forward, +X to its left) and in radians.
// Positive yaw turns left, positive pitch leans forward, positive roll leans toward the character's right.
struct Posture {
    base::Vec3 pelvis;
    float hips_yaw = 0.0f;
    float torso_yaw = 0.0f;
    float torso_pitch = 0.0f;
    float torso_roll = 0.0f;
    float breath = 0.0f;
    float shrug = 0.0f;
    float stretch = 0.0f;
    base::Vec3 gaze;
    std::array<Reach, 2> hands;
    std::array<Reach, 2> feet;
    std::array<float, 2> foot_yaw{};
    std::array<float, 2> foot_roll{};
    // Heel lift: positive tips the toes down about the ankle (the caller raises the ankle target to match).
    std::array<float, 2> foot_pitch{};
    // The head's own tilt on top of where it looks, so a moving torso carries it along a little.
    float head_pitch = 0.0f;
    float head_roll = 0.0f;
    std::array<base::Vec3, 4> soft;

    // When set, the right hand closes around the paddle handle: hands[kRight].target is the point on the
    // handle the palm sits on, and paddle is the paddle's orientation (blade toward +Y, face toward +Z).
    bool holds_paddle = false;
    base::Mat3 paddle;
};

struct Pose {
    SkinPalette palette;
    // Where the chest and the pelvis ended up, in the character's space, so the animator can feel their acceleration.
    base::Vec3 chest;
    base::Vec3 pelvis;
    base::Vec3 head;
    // How far the hips were turned from the bind pose (yaw, pitch and roll), for what is worn on them.
    base::Mat3 hips_turn = base::Mat3::identity();
    std::array<base::Mat3, 2> thigh{base::Mat3::identity(), base::Mat3::identity()};
    std::array<base::Vec3, 2> hip;
    std::array<base::Vec3, 2> knee;
    base::Mat4 paddle = base::Mat4::identity();
};

// The paddle comes out placed from where the hand actually ended up, so it never floats off the fingers.
Pose solve_pose(const Skeleton& skeleton, const Rig& rig, const Posture& posture);

}
