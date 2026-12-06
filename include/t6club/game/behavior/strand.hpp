#pragma once

#include <algorithm>
#include <array>
#include <cmath>

#include "t6club/base/math.hpp"

namespace T6::game {

// A hanging strand (ponytail, long hair, a scarf) simulated with Verlet integration. It is meant to be fed the head's pose
// every frame and to hand back, for each segment, the direction it points in, which is what a skinned hair bone wants:
//
//     strand.update(head_position, head_rotation, dt);
//     // for bone i:  frame.rotate(bone[i], Mat3::between(frame.direction(bone[i], bone[i + 1]), strand.direction(i)));
//
// Positions are in whatever space the root is given in. Segments keep their length, resist bending back toward the rest
// direction (stiffness), lose speed (damping) and fall (gravity), so a quick head turn whips the tail and it settles.
template <std::size_t Segments>
class Strand {
public:
    struct Params {
        float segment_length = 0.05f;
        float stiffness = 30.0f;
        float damping = 7.0f;
        float gravity = base::kGravity;
        // Direction the first segment points in the root's frame; later segments continue from the previous one.
        base::Vec3 rest{0.0f, -1.0f, -0.3f};
    };

    Strand() = default;
    explicit Strand(const Params& params) : params_{params} {}

    Params& params() { return params_; }

    void update(base::Vec3 root, const base::Mat3& frame, float dt) {
        const base::Vec3 rest = (frame * params_.rest).normalized();
        if (!started_) {
            for (std::size_t i = 0; i <= Segments; ++i) {
                point_[i] = root + rest * (params_.segment_length * static_cast<float>(i));
                previous_[i] = point_[i];
            }
            started_ = true;
        }

        const int steps = std::max(1, static_cast<int>(std::ceil(dt * 240.0f)));
        const float h = dt / static_cast<float>(steps);
        for (int s = 0; s < steps; ++s) {
            point_[0] = root;
            previous_[0] = root;
            for (std::size_t i = 1; i <= Segments; ++i) {
                const base::Vec3 velocity = (point_[i] - previous_[i]) * std::max(0.0f, 1.0f - params_.damping * h);
                const base::Vec3 hang = point_[i - 1] + rest * params_.segment_length;
                const base::Vec3 pull = (hang - point_[i]) * params_.stiffness;
                const base::Vec3 acceleration = pull + base::Vec3{0.0f, -params_.gravity, 0.0f};
                previous_[i] = point_[i];
                point_[i] = point_[i] + velocity + acceleration * (h * h);
            }
            for (int pass = 0; pass < 3; ++pass) {
                for (std::size_t i = 1; i <= Segments; ++i) {
                    const base::Vec3 along = point_[i] - point_[i - 1];
                    const float length = along.length();
                    if (length < 1e-6f) continue;
                    point_[i] = point_[i - 1] + along * (params_.segment_length / length);
                }
            }
        }
    }

    base::Vec3 point(std::size_t index) const { return point_[index]; }
    base::Vec3 direction(std::size_t segment) const { return (point_[segment + 1] - point_[segment]).normalized(); }

private:
    Params params_{};
    std::array<base::Vec3, Segments + 1> point_{};
    std::array<base::Vec3, Segments + 1> previous_{};
    bool started_ = false;
};

}
