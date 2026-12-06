#include "t6club/game/pose.hpp"

#include <algorithm>
#include <cmath>

#include "t6club/game/body.hpp"

namespace T6::game {

namespace {

using base::Mat3;
using base::Mat4;
using base::Vec3;

constexpr float kTorsoShare[3] = {0.35f, 0.35f, 0.30f};
constexpr float kNeckShare = 0.45f;
constexpr float kGazeCone = 0.70f;
constexpr float kClavicleFollow = 0.18f;
constexpr float kClavicleLimit = 0.30f;

constexpr float kUnit = 1.0f / kStandingHeight;
// Where the palm centre sits relative to the wrist, along the fingers and toward the palm, and how far the blade centre is above it.
constexpr float kPalmAlong = 0.060f * kUnit;
constexpr float kPalmDepth = 0.025f * kUnit;
constexpr float kBladeAbovePalm = 0.10f * kUnit;
constexpr float kGripCurl[3] = {1.0f, 1.2f, 0.9f};
constexpr float kGripThumb[2] = {-0.45f, -0.30f};
constexpr float kRelaxedCurl[3] = {0.45f, 0.55f, 0.40f};
constexpr float kRelaxedThumb[2] = {-0.20f, -0.10f};

// Each joint's rotation is its parent's, then its bind rotation, then a delta expressed in character space.
// Working in that space means a pose never depends on how the artist happened to orient the bones.
struct Frame {
    const Skeleton& skeleton;
    Vec3 root_shift;
    std::array<Vec3, kMaxJoints> position;
    std::array<Mat3, kMaxJoints> rotation;
    std::array<Mat3, kMaxJoints> delta;
    std::array<bool, kMaxJoints> touched{};

    explicit Frame(const Skeleton& source, Vec3 shift) : skeleton{source}, root_shift{shift} {
        delta.fill(Mat3::identity());
        for (std::size_t i = 0; i < skeleton.joints.size(); ++i) place(static_cast<int>(i));
    }

    void place(int j) {
        const Joint& joint = skeleton.joints[static_cast<std::size_t>(j)];
        const auto self = static_cast<std::size_t>(j);
        if (joint.parent < 0) {
            position[self] = joint.offset + (j == 0 ? root_shift : Vec3{});
            rotation[self] = delta[self] * joint.rotation;
        } else {
            const auto parent = static_cast<std::size_t>(joint.parent);
            position[self] = position[parent] + rotation[parent] * joint.offset;
            rotation[self] = delta[self] * (rotation[parent] * joint.rotation);
        }
    }

    void replace_subtree(int from) {
        touched.fill(false);
        touched[static_cast<std::size_t>(from)] = true;
        place(from);
        for (std::size_t k = static_cast<std::size_t>(from) + 1; k < skeleton.joints.size(); ++k) {
            const int parent = skeleton.joints[k].parent;
            if (parent >= 0 && touched[static_cast<std::size_t>(parent)]) {
                touched[k] = true;
                place(static_cast<int>(k));
            }
        }
    }

    void rotate(int joint, const Mat3& by) {
        delta[static_cast<std::size_t>(joint)] = by * delta[static_cast<std::size_t>(joint)];
        replace_subtree(joint);
    }

    Vec3 at(int joint) const { return position[static_cast<std::size_t>(joint)]; }
    Vec3 direction(int from, int to) const { return (at(to) - at(from)).normalized(); }

    // Which way a bone that faces +Z in bind pose faces now.
    Vec3 forward_of(int joint) const {
        const auto j = static_cast<std::size_t>(joint);
        return (rotation[j] * skeleton.bind_rotation[j].transposed()) * Vec3{0, 0, 1};
    }
};

Mat3 torso_delta(const Posture& posture, float share, float extra_pitch) {
    return Mat3::rotation_y(posture.torso_yaw * share) * Mat3::rotation_x(posture.torso_pitch * share + extra_pitch) * Mat3::rotation_z(posture.torso_roll * share);
}

Mat3 partial(Vec3 from, Vec3 to, float fraction) {
    const Vec3 axis = from.cross(to);
    const float sine = axis.length();
    if (sine < 1e-6f) return Mat3::identity();
    return Mat3::axis_angle(axis * (1.0f / sine), std::atan2(sine, from.dot(to)) * fraction);
}

void look_at(Frame& frame, const Rig& rig, Vec3 gaze) {
    const Vec3 to_gaze = gaze - frame.at(rig.head);
    if (to_gaze.length() < 1e-4f) return;
    Vec3 wanted = to_gaze.normalized();

    const Vec3 chest_forward = frame.forward_of(rig.upper_chest);
    const float angle = std::acos(base::clamp(chest_forward.dot(wanted), -1.0f, 1.0f));
    if (angle > kGazeCone) wanted = (partial(chest_forward, wanted, kGazeCone / angle) * chest_forward).normalized();

    frame.rotate(rig.neck, partial(frame.forward_of(rig.neck), wanted, kNeckShare));
    frame.rotate(rig.head, partial(frame.forward_of(rig.head), wanted, 1.0f));
}

void reach(Frame& frame, int upper, int lower, int end, const Reach& goal) {
    const Vec3 shoulder = frame.at(upper);
    const float first = (frame.at(lower) - shoulder).length();
    const float second = (frame.at(end) - frame.at(lower)).length();

    const Vec3 to_goal = goal.target - shoulder;
    const float wanted = to_goal.length();
    if (wanted < 1e-4f) return;
    const Vec3 along = to_goal * (1.0f / wanted);
    const float distance = std::clamp(wanted, std::fabs(first - second) + 1e-3f, first + second - 1e-4f);

    Vec3 bend = goal.pole - along * goal.pole.dot(along);
    bend = bend.length() > 1e-5f ? bend.normalized() : Vec3{0, 0, 1};
    const float projected = (first * first - second * second + distance * distance) / (2.0f * distance);
    const float height = std::sqrt(std::max(first * first - projected * projected, 0.0f));
    const Vec3 joint = shoulder + along * projected + bend * height;

    frame.rotate(upper, Mat3::between(frame.direction(upper, lower), (joint - shoulder).normalized()));
    frame.rotate(lower, Mat3::between(frame.direction(lower, end), (shoulder + along * distance - frame.at(lower)).normalized()));
}

// The hand's own axes in bind pose: f along the fingers, n out of the palm, t = f x n across the knuckles.
struct HandAxes {
    Vec3 fingers;
    Vec3 palm;
    Vec3 knuckles;
};

HandAxes bind_axes(const Skeleton& skeleton, int hand, int first_finger) {
    const auto h = static_cast<std::size_t>(hand);
    const Vec3 along = (skeleton.bind_position[static_cast<std::size_t>(first_finger)] - skeleton.bind_position[h]).normalized();
    const Vec3 down{0, -1, 0};
    const Vec3 palm = (down - along * down.dot(along)).normalized();
    return {along, palm, along.cross(palm)};
}

void close_fingers(Frame& frame, const Skeleton& skeleton, const Rig::Arm& arm, const Rig::Fingers& fingers, const float (&curl)[3], const float (&thumb)[2]) {
    const HandAxes bind = bind_axes(skeleton, arm.hand, fingers.index[0]);
    const auto h = static_cast<std::size_t>(arm.hand);
    const Mat3 now = frame.rotation[h] * skeleton.bind_rotation[h].transposed();
    const Vec3 knuckles = now * bind.knuckles;
    const Vec3 along = now * bind.fingers;

    for (std::size_t i = 0; i < fingers.index.size(); ++i) frame.rotate(fingers.index[i], Mat3::axis_angle(knuckles, curl[i]));
    for (std::size_t i = 0; i < fingers.thumb.size(); ++i) frame.rotate(fingers.thumb[i], Mat3::axis_angle(along, thumb[i]));
}

// The handle runs along the knuckle line, so the hand is turned until that line is the paddle's blade axis and
// the fingers keep pointing the way the forearm does, which keeps the wrist from twisting.
Mat4 grip_paddle(Frame& frame, const Skeleton& skeleton, const Rig& rig, const Posture& posture) {
    const Rig::Arm& arm = rig.arms[kRight];
    const Vec3 up = posture.paddle * Vec3{0, 1, 0};
    const Vec3 handle = posture.hands[kRight].target;

    const auto fingers_for = [&](Vec3 forearm) {
        Vec3 along = forearm - up * up.dot(forearm);
        if (along.length() < 0.2f) {
            const Vec3 forward{0, 0, 1};
            along = forward - up * up.dot(forward);
        }
        return along.normalized();
    };

    Vec3 forearm = (handle - frame.at(arm.upper)).normalized();
    for (int pass = 0; pass < 2; ++pass) {
        const Vec3 along = fingers_for(forearm);
        const Vec3 palm = up.cross(along);
        reach(frame, arm.upper, arm.fore, arm.hand, {handle - (along * kPalmAlong + palm * kPalmDepth), posture.hands[kRight].pole});
        forearm = frame.direction(arm.fore, arm.hand);
    }

    const Vec3 along = fingers_for(forearm);
    const Vec3 palm = up.cross(along);
    const HandAxes bind = bind_axes(skeleton, arm.hand, rig.fingers[kRight].index[0]);
    const auto h = static_cast<std::size_t>(arm.hand);
    const Mat3 turn = Mat3::columns(along, palm, up) * Mat3::columns(bind.fingers, bind.palm, bind.knuckles).transposed();
    frame.rotate(arm.hand, turn * skeleton.bind_rotation[h] * frame.rotation[h].transposed());
    close_fingers(frame, skeleton, arm, rig.fingers[kRight], kGripCurl, kGripThumb);

    const Vec3 palm_centre = frame.at(arm.hand) + along * kPalmAlong + palm * kPalmDepth;
    return Mat4::from(posture.paddle, palm_centre + up * kBladeAbovePalm);
}

}

std::optional<Rig> find_rig(const Skeleton& skeleton) {
    const auto need = [&](const char* name) { return skeleton.find(name); };
    Rig rig{need("Hips"), need("Spine"), need("Chest"), need("UpperChest"), need("Neck"), need("Head"),
            {Rig::Arm{need("LeftShoulder"), need("LeftArm"), need("LeftForeArm"), need("LeftHand")}, Rig::Arm{need("RightShoulder"), need("RightArm"), need("RightForeArm"), need("RightHand")}},
            {Rig::Leg{need("LeftUpLeg"), need("LeftLeg"), need("LeftFoot")}, Rig::Leg{need("RightUpLeg"), need("RightLeg"), need("RightFoot")}},
            {Rig::Fingers{{need("LeftHandIndex1"), need("LeftHandIndex2"), need("LeftHandIndex3")}, {need("LeftHandThumb1"), need("LeftHandThumb2")}},
             Rig::Fingers{{need("RightHandIndex1"), need("RightHandIndex2"), need("RightHandIndex3")}, {need("RightHandThumb1"), need("RightHandThumb2")}}}};

    const char* soft_names[4] = {"BustLeft", "BustRight", "GluteLeft", "GluteRight"};
    for (std::size_t i = 0; i < 4; ++i) {
        rig.soft[i] = skeleton.find(soft_names[i]);
        rig.soft_parent[i] = i < 2 ? rig.upper_chest : rig.hips;
    }

    const std::array<int, 6> singles{rig.hips, rig.spine, rig.chest, rig.upper_chest, rig.neck, rig.head};
    for (int index : singles) {
        if (index < 0) return std::nullopt;
    }
    for (const Rig::Arm& arm : rig.arms) {
        if (arm.shoulder < 0 || arm.upper < 0 || arm.fore < 0 || arm.hand < 0) return std::nullopt;
    }
    for (const Rig::Leg& leg : rig.legs) {
        if (leg.upper < 0 || leg.lower < 0 || leg.foot < 0) return std::nullopt;
    }
    for (const Rig::Fingers& hand : rig.fingers) {
        for (int index : hand.index) {
            if (index < 0) return std::nullopt;
        }
        for (int index : hand.thumb) {
            if (index < 0) return std::nullopt;
        }
    }
    return rig;
}

namespace {

// The collarbone swings a little toward wherever the hand is going, and lifts with each breath.
void move_shoulder(Frame& frame, const Rig::Arm& arm, Vec3 target, float shrug, float stretch, float side) {
    const Vec3 current = frame.direction(arm.shoulder, arm.upper);
    const Vec3 wanted = (target - frame.at(arm.shoulder)).normalized();
    const Vec3 axis = current.cross(wanted);
    const float angle = std::atan2(axis.length(), current.dot(wanted));
    const float follow = std::min(angle * (kClavicleFollow + 0.45f * stretch), kClavicleLimit + 0.25f * stretch);
    if (angle > 1e-5f) frame.rotate(arm.shoulder, Mat3::axis_angle(axis.normalized(), follow));
    frame.rotate(arm.shoulder, Mat3::rotation_z(shrug * side));
}

}

Pose solve_pose(const Skeleton& skeleton, const Rig& rig, const Posture& posture) {
    Frame frame{skeleton, posture.pelvis};

    frame.rotate(rig.hips, Mat3::rotation_y(posture.hips_yaw));
    frame.rotate(rig.spine, torso_delta(posture, kTorsoShare[0], 0.0f));
    frame.rotate(rig.chest, torso_delta(posture, kTorsoShare[1], 0.0f));
    frame.rotate(rig.upper_chest, torso_delta(posture, kTorsoShare[2], posture.breath));

    for (int side : {kLeft, kRight}) {
        const Rig::Leg& leg = rig.legs[static_cast<std::size_t>(side)];
        reach(frame, leg.upper, leg.lower, leg.foot, posture.feet[static_cast<std::size_t>(side)]);
        const auto foot = static_cast<std::size_t>(leg.foot);
        frame.rotate(leg.foot, skeleton.bind_rotation[foot] * frame.rotation[foot].transposed());
        const auto which = static_cast<std::size_t>(side);
        frame.rotate(leg.foot, Mat3::rotation_y(posture.foot_yaw[which]) * Mat3::rotation_x(posture.foot_pitch[which]) * Mat3::rotation_z(posture.foot_roll[which]));
    }

    look_at(frame, rig, posture.gaze);
    frame.rotate(rig.head, Mat3::rotation_x(posture.head_pitch) * Mat3::rotation_z(posture.head_roll));

    for (int side : {kLeft, kRight}) {
        const auto which = static_cast<std::size_t>(side);
        move_shoulder(frame, rig.arms[which], posture.hands[which].target, posture.shrug, side == kRight ? posture.stretch : 0.0f, side == kLeft ? 1.0f : -1.0f);
    }

    Pose pose;
    for (int side : {kLeft, kRight}) {
        const Rig::Arm& arm = rig.arms[static_cast<std::size_t>(side)];
        if (side == kRight && posture.holds_paddle) {
            pose.paddle = grip_paddle(frame, skeleton, rig, posture);
            continue;
        }
        reach(frame, arm.upper, arm.fore, arm.hand, posture.hands[static_cast<std::size_t>(side)]);
        close_fingers(frame, skeleton, arm, rig.fingers[static_cast<std::size_t>(side)], kRelaxedCurl, kRelaxedThumb);
    }

    SkinPalette& palette = pose.palette;
    for (std::size_t j = 0; j < skeleton.joints.size(); ++j) {
        const Mat3 linear = frame.rotation[j] * skeleton.bind_rotation[j].transposed();
        const Vec3 shift = frame.position[j] - linear * skeleton.bind_position[j];
        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col) palette.rows[j * 12 + static_cast<std::size_t>(row) * 4 + static_cast<std::size_t>(col)] = linear.m[static_cast<std::size_t>(row * 3 + col)];
        }
        palette.rows[j * 12 + 3] = shift.x;
        palette.rows[j * 12 + 7] = shift.y;
        palette.rows[j * 12 + 11] = shift.z;
    }

    for (std::size_t i = 0; i < rig.soft.size(); ++i) {
        if (rig.soft[i] < 0) continue;
        const auto self = static_cast<std::size_t>(rig.soft[i]) * 12;
        const auto parent = static_cast<std::size_t>(rig.soft_parent[i]) * 12;
        for (std::size_t k = 0; k < 12; ++k) palette.rows[self + k] = palette.rows[parent + k];
        palette.rows[self + 3] += posture.soft[i].x;
        palette.rows[self + 7] += posture.soft[i].y;
        palette.rows[self + 11] += posture.soft[i].z;
    }

    pose.chest = frame.at(rig.upper_chest);
    pose.pelvis = frame.at(rig.hips);
    pose.head = frame.at(rig.head);
    pose.hips_turn = frame.rotation[static_cast<std::size_t>(rig.hips)] * skeleton.bind_rotation[static_cast<std::size_t>(rig.hips)].transposed();
    for (std::size_t i = 0; i < 2; ++i) {
        const auto upper = static_cast<std::size_t>(rig.legs[i].upper);
        pose.thigh[i] = frame.rotation[upper] * skeleton.bind_rotation[upper].transposed();
        pose.hip[i] = frame.at(rig.legs[i].upper);
        pose.knee[i] = frame.at(rig.legs[i].lower);
    }
    return pose;
}

}
