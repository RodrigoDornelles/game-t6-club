#include "game/game.hpp"

#include <cmath>
#include <utility>

namespace pingping::game {

namespace {

using base::Mat4;
using base::Vec3;

constexpr bool pressed(bool now, bool before) { return now && !before; }

constexpr Dir direction_of(const Input& input) {
    if (input.dpad_up) return Dir::Up;
    if (input.dpad_down) return Dir::Down;
    if (input.dpad_left) return Dir::Left;
    if (input.dpad_right) return Dir::Right;
    return Dir::None;
}

constexpr float kTuningStep = 0.05f;
constexpr float kAggressionStep = 0.1f;
constexpr float kTuningLimit = 8.0f;
constexpr float kFittingFocusHeight = 0.52f * kStandingHeight;
constexpr float kFittingFocusStiffness = 7.0f;
constexpr float kFittingPitch = 0.12f;
constexpr float kFittingTurn = 0.9f;
constexpr float kFittingDistance = 2.6f;
constexpr float kFittingNearest = 0.8f;
constexpr float kFittingFarthest = 5.0f;

Vec3 focus_of(const Mat4& placement) { return {placement.m[12], placement.m[13] + kFittingFocusHeight, placement.m[14]}; }

}

Game::Game(Match match, Skeleton skeleton)
    : match_{match},
      skeleton_{std::move(skeleton)},
      rig_{find_rig(skeleton_)},
      rally_{match_.court()},
      animators_{Animator{Side::Home, match_.court()}, Animator{Side::Away, match_.court()}} {
    scene_.sun = Vec3{0.35f, 0.85f, 0.40f}.normalized();
    scene_.sky = {0.60f, 0.74f, 0.86f};
    scene_.camera.fov_y = 0.80f;
    scene_.camera.near_plane = 0.1f;
    scene_.camera.far_plane = 40.0f;
    scene_.props.reserve(12);
    fitting_camera_.allow_distance(kFittingNearest, kFittingFarthest);
    compose();
}

void Game::fit(Side side) {
    if (fitting_ && tuning_.side == side) {
        fitting_ = false;
        return;
    }
    fitting_ = true;
    tuning_.side = side;
    rally_.set_control(Side::Home, Control::Bot);
    const Mat4 placement = animators_[index_of(side)].placement();
    fitting_focus_.snap(focus_of(placement));
    fitting_camera_.frame(fitting_focus_.value(), std::atan2(placement.m[8], placement.m[10]) + kFittingTurn, kFittingPitch, kFittingDistance);
}

void Game::nudge(Trait trait, float direction) {
    Proportions shape = match_.player(tuning_.side).appearance.shape;
    float& value = value_of(shape, trait);
    value = base::clamp(std::round((value + direction * kTuningStep) / kTuningStep) * kTuningStep, -kTuningLimit, kTuningLimit);
    match_.reshape(tuning_.side, shape);
}

void Game::update(const Input& input, float dt) {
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
    } else if (pressed(input.toggle_human, previous_.toggle_human)) {
        rally_.set_control(Side::Home, rally_.control(Side::Home) == Control::Bot ? Control::Human : Control::Bot);
    } else if (rally_.control(Side::Home) == Control::Bot && pressed(input.attack, previous_.attack)) {
        rally_.set_control(Side::Home, Control::Human);
        takeover_held_ = true;
    }
    if (!input.attack) takeover_held_ = false;
    const bool human = rally_.control(Side::Home) == Control::Human;
    if (human) {
        const Command command = controller_.update({input.attack && !takeover_held_, direction_of(input), input.move_x, input.move_y, input.strong, input.light, input.block, input.jump, input.malice}, rally_.window(Side::Home), dt);
        if (command.jump) rally_.jump(Side::Home);
        if (command.commit) rally_.commit(Side::Home, command.chord, command.charge);
        rally_.set_charge(Side::Home, command.charging, command.charge, command.charge_chord, command.restless);
        rally_.set_tendency(Side::Home, command.tendency_x, command.tendency_z);
    }
    const bool pad_tuning = !human && !fitting_;
    for (Side side : kSides) {
        if (!pad_tuning) continue;
        const bool now = side == Side::Home ? input.pick_home_skin : input.pick_away_skin;
        const bool before = side == Side::Home ? previous_.pick_home_skin : previous_.pick_away_skin;
        if (pressed(now, before)) match_.pick_skin(side, next(match_.player(side).appearance.skin));
    }

    const float push = static_cast<float>(pressed(input.aggression_up, previous_.aggression_up)) - static_cast<float>(pressed(input.aggression_down, previous_.aggression_down));
    if (push != 0.0f) rally_.set_aggression(tuning_.side, std::round((rally_.aggression(tuning_.side) + push * kAggressionStep) / kAggressionStep) * kAggressionStep);
    if (pressed(input.toggle_skirt, previous_.toggle_skirt)) match_.toggle_skirt(Side::Away);
    for (Side side : kSides) animators_[index_of(side)].wear_skirt(match_.player(side).appearance.skirt);
    if (pad_tuning && pressed(input.tune_next_player, previous_.tune_next_player)) tuning_.side = opposite(tuning_.side);
    if (pad_tuning && pressed(input.tune_next_trait, previous_.tune_next_trait)) tuning_.trait = next(tuning_.trait);
    const float direction = pad_tuning ? static_cast<float>(pressed(input.tune_up, previous_.tune_up)) - static_cast<float>(pressed(input.tune_down, previous_.tune_down)) : 0.0f;
    if (direction != 0.0f) nudge(tuning_.trait, direction);
    previous_ = input;

    const float pad_x = static_cast<float>(input.dpad_right) - static_cast<float>(input.dpad_left);
    const float pad_y = static_cast<float>(input.dpad_up) - static_cast<float>(input.dpad_down);
    OrbitCamera& camera = fitting_ ? fitting_camera_ : camera_;
    if (fitting_) fitting_camera_.aim(fitting_focus_.update(focus_of(animators_[index_of(tuning_.side)].placement()), kFittingFocusStiffness, dt));
    camera.steer(human ? input.orbit : base::clamp(input.orbit + input.move_x + pad_x, -1.0f, 1.0f), human ? input.tilt : base::clamp(input.tilt + input.move_y + pad_y, -1.0f, 1.0f), input.zoom, dt);

    rally_.update(dt);
    if (rig_) {
        for (Side side : kSides) animators_[index_of(side)].update(skeleton_, *rig_, rally_, match_.player(side).appearance.shape, dt);
    }
    compose();
}

void Game::compose() {
    scene_.camera.view = (fitting_ ? fitting_camera_ : camera_).view();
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

}
