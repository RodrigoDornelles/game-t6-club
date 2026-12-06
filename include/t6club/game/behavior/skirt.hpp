#pragma once

#include <array>

#include "t6club/base/math.hpp"
#include "t6club/game/behavior/damped.hpp"
#include "t6club/game/scene.hpp"

namespace T6::game {

// Everything the skirt needs to know about the body this frame. Lengths of the points are in the character's units (one tall), the
// shift is in meters.
struct SkirtBody {
    base::Vec3 pelvis;
    base::Mat3 hips_turn = base::Mat3::identity();
    std::array<base::Vec3, 2> hips;
    std::array<base::Vec3, 2> knees;
    std::array<base::Mat3, 2> thighs{base::Mat3::identity(), base::Mat3::identity()};
    std::array<base::Vec3, 2> glutes;
    base::Vec3 shift;
    float spin = 0.0f;
    float width = 1.0f;
    float back = 1.0f;
    // How much thicker the thighs are than the authored ones (1 is as authored): the cloth keeps its distance from them accordingly.
    float thighs_girth = 1.0f;
};

// Cloth by position-based dynamics, cheap enough to run on the CPU of a Mali-400 box: a 20x5 grid (60 free points) whose top two rings
// ride the hips. Each point is pulled toward where the thighs would carry it (the skirt is, in effect, skinned to the legs and drawn
// forward when a leg goes forward), kept at a distance from its neighbours, never allowed far from that target, and pushed out of the
// thighs. The character's own movement is fed in as inertia so the cloth lags and swings instead of being glued to the body.
class Skirt {
public:
    void update(const SkirtBody& body, float dt);

    const SkirtShape& shape() const { return shape_; }
    void reset() { started_ = false; }

private:
    static constexpr std::size_t kPoints = kSkirtSectors * kSkirtRings;

    std::array<base::Vec3, kPoints> position_;
    std::array<base::Vec3, kPoints> previous_;
    std::array<Damped<base::Vec3>, kPoints> lagged_;
    SkirtShape shape_;
    bool started_ = false;
};

}
