#include "t6club/game/behavior/footwork.hpp"

#include <algorithm>
#include <cmath>

namespace T6::game {

namespace {

using base::Mat3;
using base::Vec3;

constexpr float kLateralThreshold = 0.15f;
constexpr float kBackwardThreshold = 0.09f;
constexpr float kForwardThreshold = 0.14f;
constexpr float kLateralStep = 0.42f;
constexpr float kBackwardStep = 0.20f;
constexpr float kForwardStep = 0.45f;
constexpr float kToeOut = 0.40f;
constexpr float kDragEdge = 0.85f;
constexpr float kLungeStep = 1.10f;
constexpr float kDragMinimum = 0.32f;
constexpr float kMaxSpread = 1.30f;

float smooth(float u) { return u * u * (3.0f - 2.0f * u); }

}

void Footwork::update(Vec3 body, Vec3 velocity, float facing, float half_stance, float urgency, Vec3 goal, float lunge, bool grounded, float dt) {
    const Mat3 turn = Mat3::rotation_y(facing);
    const Mat3 back = Mat3::rotation_y(-facing);
    const Vec3 offsets[2] = {{half_stance, 0.0f, 0.06f}, {-half_stance, 0.0f, -0.08f}};
    const float toes[2] = {kToeOut, -kToeOut};

    Vec3 ideal[2];
    Vec3 error[2];
    if (!started_) {
        for (int i = 0; i < 2; ++i) {
            feet_[static_cast<std::size_t>(i)].planted = body + turn * offsets[i];
            feet_[static_cast<std::size_t>(i)].planted_yaw = toes[i];
        }
        last_body_ = body;
        last_facing_ = facing;
        started_ = true;
    }
    if (!grounded) {
        const Mat3 spin = Mat3::rotation_y(facing - last_facing_);
        const float settle = 1.0f - std::exp(-12.0f * dt);
        for (int i = 0; i < 2; ++i) {
            Step& foot = feet_[static_cast<std::size_t>(i)];
            const Vec3 carried = body + spin * (foot.planted - last_body_);
            const Vec3 landing = body + turn * offsets[i] + velocity * 0.12f;
            foot.planted = carried + (landing - carried) * settle;
            foot.planted.y = 0.0f;
            foot.planted_yaw += (toes[i] - foot.planted_yaw) * settle;
            foot.swinging = false;
        }
    }
    last_body_ = body;
    last_facing_ = facing;
    for (int i = 0; i < 2; ++i) {
        ideal[i] = body + turn * offsets[i] + velocity * (0.10f + 0.10f * urgency);
        error[i] = back * (ideal[i] - feet_[static_cast<std::size_t>(i)].planted);
    }

    landing_ *= std::exp(-8.0f * dt);
    friction_ = 0.0f;

    for (int i = 0; i < 2; ++i) {
        Step& foot = feet_[static_cast<std::size_t>(i)];
        const Step& other = feet_[static_cast<std::size_t>(1 - i)];

        if (foot.swinging) {
            foot.progress += dt / foot.duration;
            if (foot.progress >= 1.0f) {
                foot.planted = foot.to;
                foot.planted_yaw = foot.to_yaw;
                foot.swinging = false;
                foot.drag = false;
                if (foot.march || foot.hard) landing_ = 1.0f;
            }
        } else if (!other.swinging && grounded) {
            const float lateral = error[i].x;
            const float depth = error[i].z;
            const bool along = std::fabs(depth) > std::fabs(lateral) * 1.2f;
            const float threshold = along ? (depth > 0.0f ? kForwardThreshold : kBackwardThreshold) : kLateralThreshold * (1.0f - 0.45f * urgency);
            const float size = std::hypot(lateral, depth);
            const float other_size = std::hypot(error[1 - i].x, error[1 - i].z);

            const Vec3 trip = back * (goal + turn * offsets[i] - foot.planted);
            const bool far_trip = lunge > 0.5f && std::fabs(trip.x) > 0.40f && !along;
            const bool reaches_first = (i == 0) == (trip.x > 0.0f);
            // A long trip is started by the foot that leads it, at once, and aimed at the end of the trip, not at where the body is now.
            const bool lunging = far_trip && reaches_first;
            const bool other_goes_first = (other_size > threshold && other_size > size * 1.05f) || (far_trip && !reaches_first && !other.swinging && std::fabs(error[1 - i].x) > 0.12f);
            if ((size > threshold || lunging) && !other_goes_first) {
                const float limit = along ? (depth > 0.0f ? kForwardStep : kBackwardStep) : kLateralStep + 0.30f * urgency;
                const float scale = std::min(1.0f, limit / size);
                foot.from = foot.planted;
                foot.to = foot.planted + turn * Vec3{lateral * scale, 0.0f, depth * scale};
                if (lunging) {
                    const float reach = std::clamp(trip.x + (trip.x > 0.0f ? 0.10f : -0.10f), -kLungeStep, kLungeStep);
                    foot.to = foot.planted + turn * Vec3{reach, 0.0f, std::clamp(trip.z * 0.5f, -0.1f, 0.1f)};
                }
                Vec3 spread = back * (foot.to - other.planted);
                const float apart = std::hypot(spread.x, spread.z);
                if (apart > kMaxSpread) foot.to = other.planted + turn * (spread * (kMaxSpread / apart));
                foot.from_yaw = foot.planted_yaw;
                foot.to_yaw = toes[i];
                foot.progress = 0.0f;
                foot.swinging = true;
                foot.march = along && depth > 0.0f;
                foot.drag = false;
                foot.hard = false;
                foot.edge = 0.0f;

                if (foot.march) {
                    foot.duration = 0.21f;
                    foot.lift = 0.13f;
                } else if (along) {
                    foot.duration = 0.10f;
                    foot.lift = 0.03f;
                } else {
                    const float direction = lateral > 0.0f ? 1.0f : -1.0f;
                    const bool reaches = (i == 0) == (lateral > 0.0f);
                    const float stride = std::hypot(foot.to.x - foot.planted.x, foot.to.z - foot.planted.z);
                    if (lunging) {
                        foot.duration = 0.16f;
                        foot.lift = 0.05f;
                        foot.to_yaw = toes[i] + direction * 0.55f;
                        foot.hard = true;
                    } else if (reaches) {
                        foot.duration = 0.12f + 0.03f * urgency;
                        foot.lift = 0.035f;
                        foot.to_yaw = toes[i] + direction * 0.55f * urgency;
                        foot.hard = urgency > 0.4f;
                    } else if (stride > kDragMinimum) {
                        foot.duration = 0.11f + 0.07f * urgency;
                        foot.lift = 0.004f;
                        foot.drag = true;
                        foot.edge = -direction * kDragEdge;
                    } else {
                        foot.duration = 0.10f;
                        foot.lift = 0.03f;
                    }
                }
            }
        }

        Foot& out = output_[static_cast<std::size_t>(i)];
        out.position = foot.planted;
        out.yaw = foot.planted_yaw;
        out.roll = 0.0f;
        if (foot.swinging) {
            const float progress = std::min(foot.progress, 1.0f);
            out.position = foot.from + (foot.to - foot.from) * smooth(progress);
            out.position.y = foot.lift * std::sin(base::kPi * progress);
            out.yaw = foot.from_yaw + (foot.to_yaw - foot.from_yaw) * smooth(progress);
            out.roll = foot.edge * std::sin(base::kPi * std::min(1.0f, progress * 1.15f));
            // A dragged foot rubs the whole way; a lunging one only as it lands and slides to a stop.
            const float rubbing = foot.drag ? 1.0f : foot.hard ? std::clamp((progress - 0.6f) / 0.4f, 0.0f, 1.0f) : 0.0f;
            const float stride = std::hypot(foot.to.x - foot.from.x, foot.to.z - foot.from.z);
            friction_ = std::max(friction_, rubbing * stride / foot.duration * 6.0f * progress * (1.0f - progress));
        }
    }
}

}
