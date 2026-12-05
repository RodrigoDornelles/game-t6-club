#pragma once

#include <array>
#include <optional>

#include "game/animator.hpp"
#include "game/behavior/controller.hpp"
#include "game/behavior/damped.hpp"
#include "game/input.hpp"
#include "game/key_repeat.hpp"
#include "game/orbit_camera.hpp"
#include "game/scene.hpp"
#include "game/match.hpp"
#include "game/pose.hpp"
#include "game/rally.hpp"
#include "game/skeleton.hpp"

namespace pingping::game {

struct Tuning {
    Side side = Side::Home;
    Trait trait = Trait::Bust;
};

class Game {
public:
    Game(Match match, Skeleton skeleton);

    void update(const Input& input, float dt);
    const Scene& scene() const { return scene_; }
    const Match& match() const { return match_; }
    Tuning tuning() const { return tuning_; }
    const Rally& rally() const { return rally_; }
    bool fitting() const { return fitting_; }

private:
    void compose();
    void fit(Side side);
    void nudge(Trait trait, float direction);

    Match match_;
    Skeleton skeleton_;
    std::optional<Rig> rig_;
    Rally rally_;
    Controller controller_;
    std::array<Animator, 2> animators_;
    OrbitCamera camera_;
    OrbitCamera fitting_camera_;
    Damped<base::Vec3> fitting_focus_;
    std::array<KeyRepeat, 4> repeats_;
    bool fitting_ = false;
    Input previous_;
    Tuning tuning_;
    bool takeover_held_ = false;
    Scene scene_;
};

}
