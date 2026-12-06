#pragma once

#include <array>
#include <optional>

#include "t6club/game/animator.hpp"
#include "t6club/game/behavior/controller.hpp"
#include "t6club/game/behavior/damped.hpp"
#include "t6club/game/camera_rig.hpp"
#include "t6club/game/gesture.hpp"
#include "t6club/game/input.hpp"
#include "t6club/game/key_repeat.hpp"
#include "t6club/game/lineup.hpp"
#include "t6club/game/orbit_camera.hpp"
#include "t6club/game/scene.hpp"
#include "t6club/game/match.hpp"
#include "t6club/game/pose.hpp"
#include "t6club/game/rally.hpp"
#include "t6club/game/score.hpp"
#include "t6club/game/skeleton.hpp"

namespace T6::game {

struct Tuning {
    Side side = Side::Home;
    Trait trait = Trait::Bust;
};

// Playing: everything advances. Paused: nothing but the camera does, and the scene is still composed. Finished: the match has a winner,
// the players catch their breath and no new point is served.
enum class Flow : std::uint8_t { Playing, Paused, Finished };

// A place on the picture, 0..1 from the top left.
struct ScreenPoint {
    float x = 0.0f;
    float y = 0.0f;
};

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
    void restart(Lineup lineup, unsigned best_of = kDefaultBestOf, unsigned seed = 0, Side first_server = Side::Home);
    // Changes who plays each side without touching the score; a human is handed a fresh controller.
    void set_lineup(Lineup lineup);
    const Lineup& lineup() const { return lineup_; }
    void set_strict(bool strict) { rally_.set_strict(strict); }

    // A match over the network (Lineup::one_vs_remote()): this machine plays Home and the other one Away, each in its own frame. What
    // Home does is put aside for take_*() to send; what the other side sent is applied with remote_*(), mirrored into this frame.
    void set_reporting(bool on) { rally_.set_reporting(on); }
    std::optional<SwingReport> take_swing() { return rally_.take_swing(); }
    std::optional<HitReport> take_hit() { return rally_.take_hit(); }
    std::optional<bool> take_point() { return rally_.take_point(); }
    void remote_swing(const SwingReport& report) { rally_.remote_swing(Side::Away, report); }
    void remote_hit(HitReport report, float lag);
    void remote_point(bool defender_won) { rally_.remote_point(defender_won); }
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
    // The room keeps the character off to one side so a menu can sit beside it; with the menu gone the camera glides to the middle.
    void centre_room(bool centred) { fitting_shift_goal_ = centred ? 0.0f : kRoomShiftAside; }
    static constexpr float kRoomShiftAside = 0.95f;

    void set_camera(CameraStyle style) { camera_.set_style(style); }
    // Width over height of the picture, whenever it is known or changes: the cameras keep the table and both players in frame at any
    // shape, and the pointer's gestures measure their distances against the shorter side.
    void set_aspect(float aspect);
    void set_bounce(bool on) {
        for (Animator& animator : animators_) animator.bounce(on);
    }
    float aspect() const { return camera_.aspect(); }
    // Where a point of the world lands on the picture as the camera sees it right now: 0..1 from the top left, outside that when it is off
    // screen; nothing when it is behind the camera.
    std::optional<ScreenPoint> project(const base::Vec3& world) const;
    CameraStyle camera() const { return camera_.style(); }
    Tuning tuning() const { return tuning_; }
    const Rally& rally() const { return rally_; }
    // Where the player stands on the floor, in world metres.
    base::Vec3 body(Side side) const { return animators_[index_of(side)].body(); }
    // How fast the player's shoe is dragged or slid over the floor, m/s; the squeak follows it.
    float friction(Side side) const { return animators_[index_of(side)].friction(); }
    bool fitting() const { return fitting_; }

private:
    void compose();
    void fit(Side side);
    void frame(Side side, float distance, float shift);
    void nudge(Trait trait, float direction);
    void apply_lineup();
    void tune(const Input& input, float dt);
    void drive(const Input& input, float dt);
    base::Vec3 eye() const;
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
    // The points of the rally already given to the score: a point can end between two updates (a remote one arrives from outside).
    unsigned awarded_ = 0;
    std::array<Controller, 2> controllers_;
    std::array<bool, 2> release_first_{};
    std::array<Animator, 2> animators_;
    CameraRig camera_;
    Gesture gesture_;
    OrbitCamera fitting_camera_;
    Damped<base::Vec3> fitting_focus_;
    std::array<KeyRepeat, 4> repeats_;
    bool fitting_ = false;
    float fitting_shift_ = 0.0f;
    float fitting_shift_goal_ = 0.0f;
    Input previous_;
    Tuning tuning_;
    Scene scene_;
};

}
