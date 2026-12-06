#include "t6club/game/game.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace T6::game {

namespace {

using base::Mat4;
using base::Vec3;

constexpr bool pressed(bool now, bool before) { return now && !before; }

constexpr Dir direction_of(const PadState& pad) {
    if (pad.dpad_up) return Dir::Up;
    if (pad.dpad_down) return Dir::Down;
    if (pad.dpad_left) return Dir::Left;
    if (pad.dpad_right) return Dir::Right;
    return Dir::None;
}

constexpr bool strokes(const PadState& pad) { return pad.action || pad.strong || pad.light || pad.block || pad.jump; }

constexpr float kTuningStep = 0.05f;
constexpr float kAggressionStep = 0.1f;
constexpr float kTuningLimit = 8.0f;
constexpr float kFittingFocusHeight = 0.52f * kStandingHeight;
constexpr float kFittingFocusStiffness = 7.0f;
constexpr float kFittingPitch = 0.12f;
constexpr float kFittingTurn = 0.9f;
constexpr float kFittingDistance = 3.1f;
// The menu's fitting room stands further back and moves the character to the left third of the screen, clear of the panel on the right.
constexpr float kRoomDistance = 3.4f;
constexpr float kRoomShift = Game::kRoomShiftAside;
constexpr float kShiftRate = 5.0f;
// The reference aspect the fitting room's shift was drawn for; a narrower screen has less width to shift into.
constexpr float kRoomAspect = 16.0f / 9.0f;
// Where the first-person eye sits relative to the head joint, in the character's own space (one unit tall): just ahead of the face
// and a little up, so the head's own mesh stays behind the near plane.
constexpr Vec3 kEyeOffset{0.0f, 0.045f, 0.075f};
constexpr Vec3 kFallbackHead{0.0f, 0.90f, 0.0f};
constexpr float kFittingFov = 0.80f;
constexpr float kFittingNear = 0.1f;
constexpr float kFittingNearest = 0.8f;
constexpr float kFittingFarthest = 5.0f;

Vec3 focus_of(const Mat4& placement) { return {placement.m[12], placement.m[13] + kFittingFocusHeight, placement.m[14]}; }

Vec3 transform_point(const Mat4& m, const Vec3& p) {
    return {m.m[0] * p.x + m.m[4] * p.y + m.m[8] * p.z + m.m[12], m.m[1] * p.x + m.m[5] * p.y + m.m[9] * p.z + m.m[13],
            m.m[2] * p.x + m.m[6] * p.y + m.m[10] * p.z + m.m[14]};
}

// Pads and the pointer both play the same side: the pointer's gesture is added to port 0's pad.
void merge(PadState& pad, const PadState& gesture) {
    pad.action = pad.action || gesture.action;
    pad.dpad_up = pad.dpad_up || gesture.dpad_up;
    pad.dpad_down = pad.dpad_down || gesture.dpad_down;
    pad.dpad_left = pad.dpad_left || gesture.dpad_left;
    pad.dpad_right = pad.dpad_right || gesture.dpad_right;
}

}

Game::Game(Match match, Skeleton skeleton, Lineup lineup)
    : match_{match},
      skeleton_{std::move(skeleton)},
      rig_{find_rig(skeleton_)},
      rally_{match_.court()},
      lineup_{lineup},
      animators_{Animator{Side::Home, match_.court()}, Animator{Side::Away, match_.court()}} {
    scene_.sun = Vec3{0.35f, 0.85f, 0.40f}.normalized();
    scene_.sky = {0.60f, 0.74f, 0.86f};
    scene_.camera.fov_y = camera_.fov();
    scene_.camera.near_plane = camera_.near_plane();
    scene_.camera.far_plane = 40.0f;
    scene_.props.reserve(12);
    fitting_camera_.allow_distance(kFittingNearest, kFittingFarthest);
    apply_lineup();
    compose();
}

void Game::set_aspect(float aspect) {
    camera_.set_aspect(aspect);
    gesture_.set_aspect(camera_.aspect());
}

Vec3 Game::eye() const {
    const Animator& home = animators_[index_of(Side::Home)];
    const Vec3 head = rig_ ? home.pose().head : kFallbackHead;
    return transform_point(home.placement(), head + kEyeOffset);
}

void Game::apply_lineup() {
    for (Side side : kSides) {
        const std::size_t i = index_of(side);
        rally_.set_control(side, lineup_.human(side) ? Control::Human : lineup_.remote(side) ? Control::Remote : Control::Bot);
        rally_.set_charge(side, false, 0.0f);
        controllers_[i] = Controller{};
        release_first_[i] = true;
    }
    if (!lineup_.spectating()) fitting_ = false;
}

void Game::remote_hit(HitReport report, float lag) {
    const auto turned = [](Vec3 v) { return Vec3{-v.x, v.y, -v.z}; };
    report.origin = turned(report.origin);
    report.spin = turned(report.spin);
    report.landing_x = -report.landing_x;
    report.landing_z = -report.landing_z;
    rally_.remote_hit(Side::Away, report, lag);
}

void Game::restart(Lineup lineup, unsigned best_of, unsigned seed, Side first_server) {
    lineup_ = lineup;
    if (seed != 0) {
        const bool strict = rally_.strict();
        rally_ = Rally{match_.court()};
        rally_.set_strict(strict);
        rally_.reseed(seed);
    }
    score_ = Score{best_of, first_server};
    flow_ = Flow::Playing;
    awarded_ = rally_.points();
    apply_lineup();
    rally_.restart(score_.server());
}

void Game::set_lineup(Lineup lineup) {
    lineup_ = lineup;
    apply_lineup();
}

void Game::pause() {
    if (flow_ == Flow::Playing) flow_ = Flow::Paused;
}

void Game::resume() {
    if (flow_ != Flow::Paused) return;
    flow_ = Flow::Playing;
    apply_lineup();
}

void Game::fit(Side side) {
    if (fitting_ && tuning_.side == side) {
        fitting_ = false;
        return;
    }
    frame(side, kFittingDistance, 0.0f);
}

void Game::frame(Side side, float distance, float shift) {
    fitting_ = true;
    fitting_shift_ = fitting_shift_goal_ = shift;
    tuning_.side = side;
    const Mat4 placement = animators_[index_of(side)].placement();
    fitting_focus_.snap(focus_of(placement));
    fitting_camera_.frame(fitting_focus_.value(), std::atan2(placement.m[8], placement.m[10]) + kFittingTurn, kFittingPitch, distance);
}

void Game::fitting_room(std::optional<Side> side) {
    if (!side) {
        fitting_ = false;
        return;
    }
    if (!fitting_) {
        restart(Lineup::cpu_vs_cpu());
        rally_.relax();
        pause();
    }
    frame(*side, kRoomDistance, kRoomShift);
}

void Game::nudge(Trait trait, float direction) {
    Proportions shape = match_.player(tuning_.side).appearance.shape;
    float& value = value_of(shape, trait);
    value = base::clamp(std::round((value + direction * kTuningStep) / kTuningStep) * kTuningStep, -kTuningLimit, kTuningLimit);
    match_.reshape(tuning_.side, shape);
}

// The preview scene, only when nobody is playing: the pad buttons that tune a body are the ones a human plays with.
void Game::tune(const Input& input, float dt) {
    if (pressed(input.fit_home, previous_.fit_home)) fit(Side::Home);
    if (pressed(input.fit_away, previous_.fit_away)) fit(Side::Away);
    if (fitting_) {
        for (Trait trait : kTraits) {
            const std::size_t i = static_cast<std::size_t>(trait);
            if (repeats_[i].fire(input.adjust[i] != 0.0f, dt)) {
                tuning_.trait = trait;
                nudge(trait, input.adjust[i]);
            }
        }
    } else {
        for (Side side : kSides) {
            const bool now = side == Side::Home ? input.pick_home_skin : input.pick_away_skin;
            const bool before = side == Side::Home ? previous_.pick_home_skin : previous_.pick_away_skin;
            if (pressed(now, before)) match_.pick_skin(side, next(match_.player(side).appearance.skin));
        }
        if (pressed(input.tune_next_player, previous_.tune_next_player)) tuning_.side = opposite(tuning_.side);
        if (pressed(input.tune_next_trait, previous_.tune_next_trait)) tuning_.trait = next(tuning_.trait);
        const float direction = static_cast<float>(pressed(input.tune_up, previous_.tune_up)) - static_cast<float>(pressed(input.tune_down, previous_.tune_down));
        if (direction != 0.0f) nudge(tuning_.trait, direction);
    }
    const float push = static_cast<float>(pressed(input.aggression_up, previous_.aggression_up)) - static_cast<float>(pressed(input.aggression_down, previous_.aggression_down));
    if (push != 0.0f) rally_.set_aggression(tuning_.side, std::round((rally_.aggression(tuning_.side) + push * kAggressionStep) / kAggressionStep) * kAggressionStep);
    if (pressed(input.toggle_skirt, previous_.toggle_skirt)) match_.toggle_skirt(Side::Away);
}

// A button already down when the controller was handed over (a menu item confirmed with it) is ignored until it is let go.
void Game::drive(const Input& input, float dt) {
    for (Side side : kSides) {
        if (!lineup_.human(side)) continue;
        const std::size_t i = index_of(side);
        const PadState& pad = input.pads[Lineup::port_of(side)];
        if (!strokes(pad)) release_first_[i] = false;
        const bool live = !release_first_[i];
        const Pad played{pad.action && live, direction_of(pad), pad.stick_x, pad.stick_y, pad.strong && live, pad.light && live, pad.block && live, pad.jump && live, pad.malice};
        const Command command = controllers_[i].update(played, rally_.window(side), dt, rally_.meeting().time);
        if (command.jump) rally_.jump(side);
        if (command.commit) rally_.commit(side, command.chord, command.charge);
        rally_.set_charge(side, command.charging, command.charge, command.charge_chord, command.restless);
        rally_.set_tendency(side, command.tendency_x, command.tendency_z);
    }
}

void Game::award() {
    score_.point_to(rally_.point_winner());
    rally_.set_server(score_.server());
    if (!score_.finished()) return;
    flow_ = Flow::Finished;
    rally_.halt(true);
    for (Side side : kSides) rally_.set_charge(side, false, 0.0f);
}

void Game::advance(float dt) {
    rally_.update(dt);
    if (rally_.points() != awarded_) {
        awarded_ = rally_.points();
        award();
    }
    animate(dt);
}

void Game::animate(float dt) {
    if (!rig_) return;
    for (Side side : kSides) animators_[index_of(side)].update(skeleton_, *rig_, rally_, match_.player(side).appearance.shape, dt);
}

void Game::update(const Input& input, float dt) {
    const bool playing = flow_ == Flow::Playing;
    if (playing && lineup_.spectating()) tune(input, dt);
    Input played = input;
    if (playing && lineup_.human(Side::Home)) merge(played.pads[0], gesture_.update(input.pointer, dt));
    else gesture_.reset();
    if (playing) drive(played, dt);
    previous_ = input;

    for (Side side : kSides) animators_[index_of(side)].wear_skirt(match_.player(side).appearance.skirt);

    CameraDrive steer{input.orbit, input.tilt, input.zoom};
    if (playing && lineup_.spectating()) {
        const PadState& pad = input.pads[0];
        const float pad_x = static_cast<float>(pad.dpad_right) - static_cast<float>(pad.dpad_left);
        const float pad_y = static_cast<float>(pad.dpad_up) - static_cast<float>(pad.dpad_down);
        steer.orbit = base::clamp(input.orbit + pad.stick_x + pad_x, -1.0f, 1.0f);
        steer.tilt = base::clamp(input.tilt + pad.stick_y + pad_y, -1.0f, 1.0f);
        if ((steer.orbit != 0.0f || steer.tilt != 0.0f) && camera_.style() != CameraStyle::Free) camera_.set_style(CameraStyle::Free);
    }
    if (fitting_) {
        fitting_camera_.steer(steer.orbit, steer.tilt, steer.zoom, dt);
        const Vec3 followed = fitting_focus_.update(focus_of(animators_[index_of(tuning_.side)].placement()), kFittingFocusStiffness, dt);
        const float yaw = fitting_camera_.yaw();
        fitting_shift_ += (fitting_shift_goal_ - fitting_shift_) * (1.0f - std::exp(-kShiftRate * dt));
        const float shift = fitting_shift_ * std::min(1.0f, camera_.aspect() / kRoomAspect);
        fitting_camera_.aim(followed + Vec3{std::cos(yaw), 0.0f, -std::sin(yaw)} * shift);
        steer = {};
    }
    camera_.update(steer, {rally_.ball().position, eye()}, dt);

    if (flow_ != Flow::Paused) advance(dt);
    else if (fitting_) animate(dt);
    compose();
}

void Game::compose() {
    scene_.camera.view = fitting_ ? fitting_camera_.view() : camera_.view();
    scene_.camera.fov_y = fitting_ ? kFittingFov : camera_.fov();
    scene_.camera.near_plane = fitting_ ? kFittingNear : camera_.near_plane();
    scene_.props.clear();
    scene_.props.push_back({ModelId::Floor, Mat4::identity(), std::nullopt});
    scene_.props.push_back({ModelId::Table, Mat4::identity(), std::nullopt});

    for (Side side : kSides) {
        const Appearance& look = match_.player(side).appearance;
        const Animator& animator = animators_[index_of(side)];
        const Mat4 placement = animator.placement();

        int pose = -1;
        if (rig_) {
            pose = static_cast<int>(index_of(side));
            const Pose& solved = animator.pose();
            scene_.palettes[index_of(side)] = solved.palette;
            scene_.props.push_back({ModelId::Paddle, placement * solved.paddle, std::nullopt, -1});
        }
        scene_.props.push_back({character_model(side), placement, look.skin, pose});
        if (animator.wearing_skirt()) {
            scene_.skirts[index_of(side)] = animator.skirt();
            scene_.props.push_back({skirt_model(side), placement, look.skin, -1});
        }
    }
    scene_.props.push_back({ModelId::Ball, Mat4::translation(rally_.ball().position), std::nullopt, -1});
}

std::optional<ScreenPoint> Game::project(const base::Vec3& world) const {
    const Camera& camera = scene_.camera;
    const base::Mat4 clip = base::Mat4::perspective(camera.fov_y, camera_.aspect(), camera.near_plane, camera.far_plane) * camera.view;
    const float w = clip.m[3] * world.x + clip.m[7] * world.y + clip.m[11] * world.z + clip.m[15];
    if (w <= 1e-4f) return std::nullopt;
    const float x = (clip.m[0] * world.x + clip.m[4] * world.y + clip.m[8] * world.z + clip.m[12]) / w;
    const float y = (clip.m[1] * world.x + clip.m[5] * world.y + clip.m[9] * world.z + clip.m[13]) / w;
    return ScreenPoint{x * 0.5f + 0.5f, 0.5f - y * 0.5f};
}

}
