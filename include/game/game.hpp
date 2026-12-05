#pragma once

#include <array>
#include <optional>

#include "game/animator.hpp"
#include "game/behavior/controller.hpp"
#include "game/behavior/damped.hpp"
#include "game/camera_rig.hpp"
#include "game/input.hpp"
#include "game/key_repeat.hpp"
#include "game/lineup.hpp"
#include "game/orbit_camera.hpp"
#include "game/scene.hpp"
#include "game/match.hpp"
#include "game/pose.hpp"
#include "game/rally.hpp"
#include "game/score.hpp"
#include "game/skeleton.hpp"

namespace pingping::game {

struct Tuning {
    Side side = Side::Home;
    Trait trait = Trait::Bust;
};

// Playing: everything advances. Paused: nothing but the camera does, and the scene is still composed. Finished: the match has a winner,
// the players catch their breath and no new point is served.
enum class Flow : std::uint8_t { Playing, Paused, Finished };

class Game {
public:
    Game(Match match, Skeleton skeleton, Lineup lineup = Lineup::one_vs_cpu());

    void update(const Input& input, float dt);
    const Scene& scene() const { return scene_; }
    const Match& match() const { return match_; }
    Match& match() { return match_; }
    const Appearance& appearance(Side side) const { return match_.player(side).appearance; }

    // A new match from 0-0 with Home serving; the rally starts over, the players keep their looks. A nonzero `seed` draws new luck and
    // temperaments for the bots (a frame count will do); zero keeps the rally's own.
    void restart(Lineup lineup, unsigned best_of = kDefaultBestOf, unsigned seed = 0);
    // Changes who plays each side without touching the score; a human is handed a fresh controller.
    void set_lineup(Lineup lineup);
    const Lineup& lineup() const { return lineup_; }
    const Score& score() const { return score_; }
    Flow flow() const { return flow_; }
    bool finished() const { return flow_ == Flow::Finished; }
    void pause();
    void resume();

    // A fitting room for a menu: the first call starts a quiet match with nobody playing and freezes the rally; the camera frames `side`
    // (the characters keep breathing and the skirt keeps swaying). Calling it again with the other side moves the camera, and nullopt
    // leaves the room, which the caller follows with restart(). It restarts the match and so loses its score and flow: open it only where
    // no match is worth keeping (from the title).
    void fitting_room(std::optional<Side> side);

    void set_camera(CameraStyle style) { camera_.set_style(style); }
    CameraStyle camera() const { return camera_.style(); }
    Tuning tuning() const { return tuning_; }
    const Rally& rally() const { return rally_; }
    bool fitting() const { return fitting_; }

private:
    void compose();
    void fit(Side side);
    void frame(Side side, float distance, float shift);
    void nudge(Trait trait, float direction);
    void apply_lineup();
    void tune(const Input& input, float dt);
    void drive(const Input& input, float dt);
    void advance(float dt);
    void animate(float dt);
    void award();

    Match match_;
    Skeleton skeleton_;
    std::optional<Rig> rig_;
    Rally rally_;
    Lineup lineup_;
    Score score_;
    Flow flow_ = Flow::Playing;
    std::array<Controller, 2> controllers_;
    std::array<bool, 2> release_first_{};
    std::array<Animator, 2> animators_;
    CameraRig camera_;
    OrbitCamera fitting_camera_;
    Damped<base::Vec3> fitting_focus_;
    std::array<KeyRepeat, 4> repeats_;
    bool fitting_ = false;
    float fitting_shift_ = 0.0f;
    Input previous_;
    Tuning tuning_;
    Scene scene_;
};

}
