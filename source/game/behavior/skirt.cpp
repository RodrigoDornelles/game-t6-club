#include "t6club/game/behavior/skirt.hpp"

#include <algorithm>
#include <cmath>

#include "t6club/game/body.hpp"

namespace T6::game {

namespace {

using base::Mat3;
using base::Vec3;

constexpr float kHeight = kStandingHeight;
constexpr int kSubsteps = 2;
constexpr int kIterations = 3;
constexpr float kGravity = base::kGravity;
constexpr float kDrag = 2.2f;
constexpr float kInertia = 0.8f;
constexpr float kMaxStep = 0.05f;
constexpr float kThighTop = 0.160f;
constexpr float kThighKnee = 0.115f;
// The seat pushes the back of the hem up the more it stands out, and the cloth follows the cheeks' own motion this much.
constexpr float kRearRise = 0.05f;
constexpr float kGluteFollow = 2.2f;

// Rings from the waist to the hem, relative to the pelvis joint (at 0.45 of the height; the knee is at 0.30): how far up and the
// half-extents sideways, to the front and to the back. The top ring sits inside the body so the cloth emerges from it with no visible
// edge; the second lies on the hips, the rest open up toward the hem, a hand above the knee.
struct Ring {
    float up;
    float across;
    float front;
    float rear;
    float follow;
    float pull;
    float slack;
    float lag;
};
constexpr std::array<Ring, kSkirtRings> kRings{{
    {0.100f, 0.060f, 0.040f, 0.045f, 0.00f, 0.0f, 0.00f, 0.0f},
    {0.055f, 0.110f, 0.076f, 0.112f, 0.00f, 0.0f, 0.00f, 0.0f},
    {0.005f, 0.130f, 0.078f, 0.134f, 0.15f, 14.0f, 0.07f, 16.0f},
    {-0.045f, 0.138f, 0.082f, 0.138f, 0.40f, 6.0f, 0.15f, 9.0f},
    {-0.100f, 0.144f, 0.088f, 0.134f, 0.70f, 3.0f, 0.24f, 6.0f},
}};

constexpr std::size_t at(int sector, int ring) { return static_cast<std::size_t>(((sector + kSkirtSectors) % kSkirtSectors) * kSkirtRings + ring); }

float smooth(float u) {
    u = std::clamp(u, 0.0f, 1.0f);
    return u * u * (3.0f - 2.0f * u);
}

Vec3 rest_point(int sector, int ring, float width, float back) {
    const float angle = 2.0f * base::kPi * static_cast<float>(sector) / static_cast<float>(kSkirtSectors);
    const Ring& r = kRings[static_cast<std::size_t>(ring)];
    const float z = std::cos(angle);
    const float rise = ring >= 3 && z < 0.0f ? -z * kRearRise * (back - 1.0f) * r.follow : 0.0f;
    return Vec3{std::sin(angle) * r.across * width, r.up + rise, z * (z < 0.0f ? r.rear * back : r.front)} * kHeight;
}

// Between the legs there is no room to go sideways, so a point on the inner side is lifted or pushed forward and back instead;
// on the outer side it is pushed straight out.
Vec3 push_out(Vec3 point, Vec3 from, Vec3 to, float girth) {
    const Vec3 axis = to - from;
    const float length2 = axis.dot(axis);
    const float along = length2 > 1e-8f ? std::clamp((point - from).dot(axis) / length2, 0.0f, 1.0f) : 0.0f;
    const Vec3 closest = from + axis * along;
    Vec3 away = point - closest;
    const float radius = (kThighTop + (kThighKnee - kThighTop) * along) * girth;
    const float flat = 0.3f + 0.7f * smooth((std::fabs(point.x) - std::fabs(closest.x) + 0.04f) / 0.08f);
    away.x *= flat;
    const float distance = away.length();
    if (distance >= radius || distance < 1e-6f) return point;
    const Vec3 out = away * (radius / distance);
    return closest + Vec3{out.x / flat, out.y, out.z};
}

void keep_apart(Vec3& a, Vec3& b, float length, float weight_a, float weight_b) {
    const Vec3 delta = b - a;
    const float distance = delta.length();
    const float total = weight_a + weight_b;
    if (distance < 1e-6f || total <= 0.0f) return;
    const Vec3 correction = delta * ((distance - length) / distance / total);
    a = a + correction * weight_a;
    b = b - correction * weight_b;
}

}

void Skirt::update(const SkirtBody& body, float dt) {
    const Vec3 pelvis = body.pelvis * kHeight;
    std::array<Vec3, kPoints> rest;
    std::array<Vec3, kPoints> target;
    std::array<float, kPoints> tether{};

    for (int s = 0; s < kSkirtSectors; ++s) {
        for (int r = 0; r < kSkirtRings; ++r) {
            const Ring& ring = kRings[static_cast<std::size_t>(r)];
            const Vec3 offset = body.hips_turn * rest_point(s, r, body.width, body.back);
            const Vec3 home = pelvis + offset;
            rest[at(s, r)] = home;

            const float between = smooth(1.0f - std::fabs(offset.x) / 0.07f);
            tether[at(s, r)] = between;
            Vec3 goal = home;
            if (ring.follow > 0.0f) {
                const float left = smooth(0.5f + offset.x / 0.35f);
                for (std::size_t leg = 0; leg < 2; ++leg) {
                    const float weight = ring.follow * (leg == 0 ? left : 1.0f - left);
                    const Vec3 hip = body.hips[leg] * kHeight;
                    goal = goal + (hip + body.thighs[leg] * (home - hip) - home) * weight;
                    const float rear = std::clamp(-offset.z / 0.2f, 0.0f, 1.0f);
                    goal = goal + body.glutes[leg] * (kHeight * kGluteFollow * rear * weight);
                }
            }
            if (ring.lag > 0.0f) {
                if (!started_) lagged_[at(s, r)].snap(goal);
                goal = lagged_[at(s, r)].update(goal, ring.lag * (1.0f + 0.6f * between), dt);
            }
            target[at(s, r)] = goal;
        }
    }

    if (!started_) {
        position_ = target;
        previous_ = target;
        started_ = true;
    }

    const Mat3 spin = Mat3::rotation_y(-body.spin * kInertia);
    for (int s = 0; s < kSkirtSectors; ++s) {
        for (int r = 2; r < kSkirtRings; ++r) {
            for (Vec3* point : {&position_[at(s, r)], &previous_[at(s, r)]}) *point = pelvis + spin * (*point - pelvis) - body.shift * kInertia;
        }
    }

    const float h = dt / static_cast<float>(kSubsteps);
    const float drag = std::exp(-kDrag * h);
    for (int step = 0; step < kSubsteps; ++step) {
        for (int s = 0; s < kSkirtSectors; ++s) {
            for (int r = 0; r < kSkirtRings; ++r) {
                const std::size_t i = at(s, r);
                if (r < 2) {
                    previous_[i] = position_[i];
                    position_[i] = target[i];
                    continue;
                }
                Vec3 velocity = (position_[i] - previous_[i]) * drag;
                const float speed = velocity.length();
                if (speed > kMaxStep) velocity = velocity * (kMaxStep / speed);
                previous_[i] = position_[i];
                position_[i] = position_[i] + velocity + Vec3{0.0f, -kGravity * h * h, 0.0f};
                position_[i] = position_[i] + (target[i] - position_[i]) * (1.0f - std::exp(-kRings[static_cast<std::size_t>(r)].pull * (1.0f + 1.0f * tether[i]) * h));
            }
        }

        for (int pass = 0; pass < kIterations; ++pass) {
            for (int s = 0; s < kSkirtSectors; ++s) {
                for (int r = 0; r < kSkirtRings; ++r) {
                    const std::size_t i = at(s, r);
                    const float movable = r < 2 ? 0.0f : 1.0f;
                    if (r + 1 < kSkirtRings) keep_apart(position_[i], position_[at(s, r + 1)], (rest[i] - rest[at(s, r + 1)]).length(), movable, 1.0f);
                    if (r >= 2) keep_apart(position_[i], position_[at(s + 1, r)], (rest[i] - rest[at(s + 1, r)]).length(), 1.0f, 1.0f);
                }
            }
        }

        for (int s = 0; s < kSkirtSectors; ++s) {
            for (int r = 2; r < kSkirtRings; ++r) {
                const std::size_t i = at(s, r);
                Vec3 point = position_[i];
                for (std::size_t leg = 0; leg < 2; ++leg) point = push_out(point, body.hips[leg] * kHeight, body.knees[leg] * kHeight, body.thighs_girth);
                const Vec3 away = point - target[i];
                const float slack = kRings[static_cast<std::size_t>(r)].slack * (1.0f - 0.3f * tether[i]);
                const float distance = away.length();
                position_[i] = distance > slack ? target[i] + away * (slack / distance) : point;
            }
        }
    }

    // Cloth has no corners: each point of the lower rings is eased toward the mean of its neighbours around the skirt.
    std::array<Vec3, kPoints> eased = position_;
    for (int s = 0; s < kSkirtSectors; ++s) {
        for (int r = 3; r < kSkirtRings; ++r) {
            const float amount = r == kSkirtRings - 1 ? 0.6f : 0.4f;
            const Vec3 around = (position_[at(s - 1, r)] + position_[at(s + 1, r)]) * 0.5f;
            eased[at(s, r)] = position_[at(s, r)] + (around - position_[at(s, r)]) * amount;
        }
    }
    for (std::size_t i = 0; i < kPoints; ++i) shape_.position[i] = eased[i] * (1.0f / kHeight);
}

}
