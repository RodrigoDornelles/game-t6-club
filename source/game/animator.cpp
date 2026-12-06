#include "t6club/game/animator.hpp"

#include <algorithm>
#include <cmath>

#include "t6club/game/body.hpp"

namespace T6::game {

namespace {

using base::Mat3;
using base::Mat4;
using base::Vec3;

constexpr float kUnit = 1.0f / kStandingHeight;

constexpr float kLateralSpeed = 3.2f;
constexpr float kForwardSpeed = 2.2f;
constexpr float kBackwardSpeed = 1.1f;
constexpr float kLateralLimit = 1.3f;
constexpr float kAdvanceMin = -0.80f;
constexpr float kAdvanceMax = 1.20f;
constexpr float kBlendTime = 0.20f;
constexpr float kBaseStance = 0.32f;
constexpr float kHopHeight = 0.04f;
constexpr float kRestlessHeight = 0.025f;
constexpr float kHeelLength = 0.10f;
constexpr float kHandsApart = 0.25f;
constexpr float kDropLimit = 0.34f;
constexpr float kGazeSpeed = 2.2f;
constexpr float kHandOmega = 26.0f;
constexpr float kBodyOmega = 15.0f;
constexpr float kFreeOmega = 8.0f;
constexpr float kSkirtSoftness = 0.8f;
constexpr float kSkirtThighMargin = 0.15f;
constexpr float kFreeRange = 0.20f;
constexpr float kFreeRise = 0.06f;
constexpr float kHandLead = 2.0f / kHandOmega;
constexpr float kGripOffset = 0.10f;
constexpr float kTorsoLead = 2.0f / kBodyOmega;

float smooth(float u) { return u * u * (3.0f - 2.0f * u); }
float phase(float value, float from, float to) { return std::clamp((value - from) / (to - from), 0.0f, 1.0f); }
// Joints bend only so far: past the middle of the range an angle is squeezed toward its limit, so no stack of small leans and turns can
// ever add up to a body twisted like a wrung cloth.
float bounded(float value, float low, float high) {
    const float middle = 0.5f * (low + high);
    const float half = 0.5f * (high - low);
    return middle + half * std::tanh((value - middle) / half);
}

float smoothing(float rate, float dt) { return 1.0f - std::exp(-rate * dt); }
constexpr float kCapRelease = 9.0f;

// How much the body is committed to the contact: low balls only bend the knees while the stroke is actually happening.
float commitment(float tau) { return smooth(phase(tau, -0.35f, -0.05f)) * (1.0f - smooth(phase(tau, 0.10f, 0.50f))); }

// Critically damped chase of a target with a speed ceiling in each direction.
void chase(float& position, float& velocity, float target, float omega, float max_negative, float max_positive, float dt) {
    velocity += (omega * omega * (target - position) - 2.0f * omega * velocity) * dt;
    velocity = std::clamp(velocity, -max_negative, max_positive);
    position += velocity * dt;
}

struct Coil {
    float hips;
    float chest;
    float deep;
};

// How far the hips and chest turn away from the table to load a stroke. `at` is the contact point in the court frame relative to the
// stance, `side` is -1 for a forehand and 1 for a backhand. A ball deep behind the stance asks a forehand for a big coil (the paddle goes
// low behind the hip) and a backhand for a small one (the paddle stays in front); a ball wide of the stance asks for more of either.
Coil coil_for(Vec3 at, float side, float rushed) {
    const float forehand = side < 0.0f ? 1.0f : 0.0f;
    const float across = side * (at.x + 0.15f);
    const float bearing = std::atan2(at.z, across);
    const float deep = smooth(phase(0.35f - at.z, 0.0f, 0.60f));
    const float wide = smooth(phase(across, 0.35f, 0.85f));
    const float hips = 0.30f + 0.10f * forehand + (0.15f + 0.45f * forehand) * deep + 0.20f * forehand * wide + 0.30f * rushed;
    const float separation = 0.25f + (0.10f + 0.25f * forehand) * deep;
    const float chest = std::clamp(std::max(hips + separation, -0.75f - bearing), -0.30f, 1.75f);
    return {std::min(chest - separation, 1.05f), chest, deep};
}

}

Vec3 Animator::body() const { return court_.stand_position(side_) + Vec3{x_, 0.0f, forward_z() * advance_}; }

Mat4 Animator::placement() const { return Mat4::translation(body()) * Mat4::rotation_y(facing()) * Mat4::scaling(kStandingHeight); }

Vec3 Animator::to_local(Vec3 world) const { return Mat3::rotation_y(-facing()) * (world - body()); }

StrokeKey Animator::key_for(const Play& play, float tau, float loaded) const {
    Vec3 contact = to_local(play.contact);
    if (play.short_by > 0.0f) {
        const float flat = std::hypot(contact.x, contact.z);
        if (flat > 1e-3f) {
            const float keep = std::max(flat - play.short_by, 0.0f) / flat;
            contact.x *= keep;
            contact.z *= keep;
        }
    }
    if (play.misses) {
        const float mirror = play.hand == Hand::Forehand ? 1.0f : -1.0f;
        contact = contact + Vec3{0.25f * mirror, -0.12f, -0.20f};
    }
    return stroke_key(play.hand, play.spin, tau, contact, loaded, play.deep);
}

void Animator::begin_play(const Rally& rally) {
    previous_play_ = play_;
    previous_tau_ = tau_;
    switch_time_ = 0.0f;

    const Vec3 contact = rally.meeting().point;
    const float local_x = side_x() * (contact.x - x_);

    // The forehand zone reaches into the backhand side when there is time to walk round the ball (the harder the player hits, the
    // further): such a ball is pulled through from behind with the paddle arm coiled back, not met across the body.
    const float around = smooth(phase(rally.meeting().time, 0.55f, 0.85f)) * (0.4f + 0.6f * style_.power);
    play_.hand = local_x > 0.20f + 0.55f * around ? Hand::Backhand : Hand::Forehand;
    play_.offset = contact_side(play_.hand);
    play_.spin = rally.planned().spin;
    play_.misses = rally.receiver_misses();
    play_.short_by = std::max(std::min(rally.stretch(), 0.38f) - 0.20f, 0.0f) * 0.8f;
    since_play_ = 0.0f;
    play_.contact = contact;
    swung_ = false;
    swing_time_ = 0.0f;

    const float stand = std::fabs(court_.stand_position(side_).z);
    const float side = std::fabs(std::clamp(contact.x - side_x() * play_.offset, -kLateralLimit, kLateralLimit) - x_);
    const float depth = std::fabs(std::clamp(stand - (std::fabs(contact.z) + contact_ahead()), kAdvanceMin, kAdvanceMax) - advance_);
    span_ = std::max(side, depth * 0.8f);
}

void Animator::move(const Rally& rally, bool receiving, bool resting, bool airborne, float sure, float dt) {
    const float stand = std::fabs(court_.stand_position(side_).z);
    float target_x = rally.center_x(side_);
    float target_advance = (resting ? 0.0f : 0.05f + style_.advance) + 0.25f * rally.lean_z(side_);
    float time = 1.0f;

    if (receiving) {
        // Once the stroke is known the player positions for it: sooner, with room for a heavy swing and close in for a dead ball.
        const float heft = heft_.value();
        target_x = std::clamp(play_.contact.x - side_x() * play_.offset * (1.0f + 0.25f * heft * sure), -kLateralLimit, kLateralLimit);
        target_advance = std::clamp(stand - (std::fabs(play_.contact.z) + contact_ahead()) + sure * (0.08f - 0.18f * heft), kAdvanceMin, kAdvanceMax);
        time = std::max(rally.meeting().time - 0.10f - 0.06f * sure, 0.06f);
    }

    const float lateral_need = std::fabs(target_x - x_) / time;
    const float advance_need = (target_advance - advance_) > 0.0f ? (target_advance - advance_) / time * 1.4f : (advance_ - target_advance) / time * 2.5f;
    goal_x_ = target_x;
    goal_advance_ = target_advance;
    const float need = receiving ? std::max(lateral_need, advance_need) : 0.0f;
    const float far = receiving && tau_ < 0.05f ? std::clamp((span_ - 0.22f) / 0.45f, 0.0f, 1.0f) : 0.0f;
    lunge_ = std::clamp((span_ - 0.30f) / 0.30f, 0.0f, 1.0f) * (far > 0.0f ? 1.0f : 0.0f);
    urgency_ += (std::max({std::clamp((need - 1.6f) / 3.0f, 0.0f, 1.0f), far, 0.7f * rushed_}) - urgency_) * smoothing(10.0f, dt);

    const float calm = resting ? 0.45f : 1.0f;
    const float omega = (7.0f + 4.0f * urgency_ + 2.5f * sure) * calm;
    // The legs obey the rules' ceilings: nothing runs faster than the reach model says, and nothing moves before the player has had the
    // time to react to the new ball, so a ball that is too far or too soon is simply not reached.
    const float started = receiving ? smooth(phase(since_play_, rally.reaction(side_) - 0.03f, rally.reaction(side_) + 0.05f)) : 1.0f;
    const float top_goal = (resting ? kLateralSpeed * 0.5f : rally.run_speed(side_) * (1.0f + 0.10f * urgency_)) * calm * started;
    const float forward_goal = (resting ? kForwardSpeed : rally.advance_speed(side_) * (1.0f + 0.10f * urgency_)) * calm * started;
    // A ceiling that rises at once but falls over a few frames, so a run still under way when a new ball arrives eases off instead of stopping dead.
    lateral_cap_ += (top_goal - lateral_cap_) * (top_goal > lateral_cap_ ? 1.0f : smoothing(kCapRelease, dt));
    forward_cap_ += (forward_goal - forward_cap_) * (forward_goal > forward_cap_ ? 1.0f : smoothing(kCapRelease, dt));
    const float top = lateral_cap_;
    const float forward = forward_cap_;
    if (airborne) {
        x_ += velocity_x_ * dt;
        advance_ += velocity_advance_ * dt;
    } else {
        chase(x_, velocity_x_, target_x, omega, top, top, dt);
        chase(advance_, velocity_advance_, target_advance, omega, kBackwardSpeed * calm * std::max(started, 0.4f), forward, dt);
    }
    x_ = std::clamp(x_, -kLateralLimit, kLateralLimit);
    advance_ = std::clamp(advance_, kAdvanceMin, kAdvanceMax);

    stamina_.exert(0.008f * (std::fabs(velocity_x_) + std::fabs(velocity_advance_)) * dt);
}

void Animator::update(const Skeleton& skeleton, const Rig& rig, const Rally& rally, const Proportions& shape, float dt) {
    const float ankle = skeleton.bind_position[static_cast<std::size_t>(rig.legs[kLeft].foot)].y;
    const bool resting = rally.phase() == Phase::Resting;
    const bool receiving = !resting && rally.receiver() == side_;

    if (receiving && !was_receiving_) begin_play(rally);
    was_receiving_ = receiving;

    since_play_ += dt;
    const float eta = rally.meeting().time;
    const Swing& own = rally.swing(side_);
    if (receiving && eta > 1e-4f) play_.contact = rally.meeting().point;
    if (own.active && !swung_) {
        swung_ = true;
        swing_time_ = 0.0f;
        play_.spin = rally.plan(side_).spin;
    }
    if (swung_) swing_time_ += dt;

    // The stroke clock runs from the press: contact is the swing's duration after it. Before the press the player only waits, and the
    // time left on the ball tells how ready he has to look.
    const float before = tau_;
    if (own.active) tau_ = own.age - own.duration;
    else if (receiving && !swung_ && eta > 1e-4f) tau_ = -eta;
    else tau_ = (swung_ ? std::max(tau_, 0.0f) : tau_) + dt;
    previous_tau_ += dt;
    switch_time_ += dt;

    const bool waiting = receiving && !swung_;
    const float rushing_goal = waiting && eta < kSwingTime - 0.02f && eta > 1e-4f ? 1.0f : 0.0f;
    rushed_ += (rushing_goal - rushed_) * smoothing(rushing_goal > 0.0f ? 12.0f : 4.0f, dt);
    const float readiness = waiting ? smooth(phase(0.95f - eta, 0.0f, 0.65f)) : 0.0f;
    const float heft = heft_.update(receiving ? rally.heft(side_) : 0.0f, 10.0f, dt);
    const float sure = decided_.update(receiving && rally.decided(side_) ? 1.0f : 0.0f, 8.0f, dt);
    const float charge_goal = heft > 0.01f ? 0.30f + 0.70f * heft : 0.0f;
    const float tension = charge_.update(charge_goal, 10.0f, dt);
    const float loaded_goal = receiving ? std::max({readiness, rushed_, tension}) : 0.0f;
    loaded_ += (loaded_goal - loaded_) * smoothing(7.0f, dt);

    if (rally.events() != seen_events_) {
        seen_events_ = rally.events();
        if (rally.last_event().side == side_ && rally.last_event().contact == Contact::Body) flinch_ = 1.0f;
        if (rally.last_event().side == side_ && rally.last_event().contact == Contact::Whiff && rally.stretch() >= 0.24f) failed_ = 1.0f;
    }
    flinch_ *= std::exp(-3.5f * dt);
    failed_ *= std::exp(-1.6f * dt);
    const bool turning = receiving || tau_ < 0.25f;
    // Whole-body turn: the paddle shoulder always goes back, by how much the ball asks of the stance the player is walking to (deep or
    // wide of it), with the hips turning less than the chest and unwinding first, 0.12 s before the contact.
    const Vec3 stance_spot = court_.stand_position(side_) + Vec3{goal_x_, 0.0f, forward_z() * goal_advance_};
    const float own_side = play_.hand == Hand::Forehand ? -1.0f : 1.0f;
    const Coil coil = coil_for(Mat3::rotation_y(-facing_yaw(side_)) * (play_.contact - stance_spot), own_side, rushed_);
    play_.deep = receiving ? coil.deep : play_.deep;
    const float hold = swung_ ? 1.0f - smooth(phase(tau_, -0.12f, 0.05f)) : std::max(readiness, rushed_);
    const float coiled = receiving || tau_ < 0.05f ? hold : 0.0f;
    // What the legs could not cover is made up for with the body: more twist, a lower waist, and the free arm held in.
    const float overreach = std::clamp(rally.stretch() / 0.30f, 0.0f, 1.0f) * (receiving ? 1.0f : 0.0f);
    reached_ += (overreach - reached_) * smoothing(6.0f, dt);
    const float hurry = std::clamp(1.0f - own.duration / std::max(kSwingTime * rally.plan(side_).swing, 1e-3f), 0.0f, 0.5f) * 2.0f * (own.active ? 1.0f : 0.0f);
    const float wanted_turn = bounded(own_side * (coil.hips + 0.45f * reached_) * (1.0f - 0.6f * hurry) * coiled, -1.25f, 1.25f);
    turn_ += (wanted_turn - turn_) * smoothing(hop_sample_.airborne ? 0.5f : turning ? 7.0f : 3.5f, dt);
    if (swung_ && before < 0.0f && tau_ >= 0.0f) stamina_.exert(stroke_effort(play_.hand, play_.spin) * (play_.misses ? 1.3f : 1.0f));

    move(rally, receiving, resting, hop_sample_.airborne, sure, dt);
    const float lunge = lunge_blend_.update(lunge_, 10.0f, dt);
    stamina_.update(dt, resting);
    rest_blend_ += ((resting ? 1.0f : 0.0f) - rest_blend_) * smoothing(3.0f, dt);

    const float fatigue = stamina_.fatigue();
    const float aggressive = aggression_.update(rally.aggression(side_), 1.2f, dt);
    const float close = closeness_.update(std::clamp((advance_ + 0.45f) / 0.95f, 0.0f, 1.0f), 2.0f, dt);
    style_ = style_for({aggressive, close, fatigue});
    const float loaded = loaded_;
    const float draw = swung_ ? smooth(phase(swing_time_, 0.0f, 0.10f)) : 0.0f;
    const auto stroke = [&](const Play& play, float tau) {
        const StrokeKey waiting_key = key_for(play, -10.0f, loaded);
        return draw > 0.999f ? key_for(play, tau, loaded) : blend(waiting_key, key_for(play, tau, loaded), draw);
    };
    StrokeKey key = stroke(play_, tau_ + kHandLead);
    StrokeKey lead = stroke(play_, tau_ + kTorsoLead);
    if (switch_time_ < kBlendTime && previous_tau_ < 1.2f) {
        const float into = smooth(switch_time_ / kBlendTime);
        key = blend(key_for(previous_play_, previous_tau_), key, into);
        lead = blend(key_for(previous_play_, previous_tau_ + kTorsoLead), lead, into);
    }
    // A heavy stroke is wound up further than the table's backswing, as soon as it is chosen and until just before the contact: paddle
    // drawn back and low, shoulder turned away, weight on the back side. The ball being late or early does not change it.
    const float wind = heft * (1.0f - smooth(phase(tau_, -0.12f, 0.02f)));
    for (StrokeKey* pose : {&key, &lead}) {
        pose->paddle = pose->paddle + Vec3{0.06f * own_side, -0.05f, -0.14f} * wind;
        pose->torso_yaw += 0.30f * own_side * wind;
        pose->torso_pitch += 0.05f * wind;
        pose->shift += 0.03f * own_side * wind;
    }
    if (rest_blend_ > 0.001f) {
        const StrokeKey rest = rest_key(fatigue);
        key = blend(key, rest, rest_blend_);
        lead = blend(lead, rest, rest_blend_);
    }

    const float committed = commitment(tau_);
    const float tempo = 1.0f + 0.4f * fatigue - 0.4f * rest_blend_;
    clock_ += dt;
    sway_ += tempo * groove_of(side_).tempo * dt;
    sway_ -= std::floor(sway_);
    const float angle = 2.0f * base::kPi * sway_;
    const float gingado = (1.0f - 0.85f * committed) * (1.0f - 0.7f * urgency_) * (1.0f - 0.5f * rest_blend_);
    const Groove::Sample groove = groove_of(side_).at(angle, clock_);
    const float bounce = groove.knee_give * gingado;
    key.paddle = key.paddle + Vec3{0.012f * std::sin(angle + 1.0f), 0.010f * std::sin(2.0f * angle), 0.010f * std::cos(angle)} * gingado;
    key.left_hand = key.left_hand + Vec3{-0.012f * std::sin(angle + 1.0f), 0.010f * std::sin(2.0f * angle + 1.0f), 0.0f} * gingado;

    const float reaching = (1.0f - rest_blend_) * smooth(phase(tau_, -0.55f, -0.12f)) * (1.0f - smooth(phase(tau_, 0.08f, 0.55f)));
    const Vec3 contact_local = to_local(play_.contact);
    const float shoulder_x = -0.14f;
    const float reach_x = contact_local.x - shoulder_x;
    const float reach_distance = std::hypot(reach_x, contact_local.z - 0.05f);
    const float stretch = smooth(phase(reach_distance, 0.30f, 0.50f)) * reaching;

    // The torso goes where the paddle cannot: sideways by the amount the ball is outside what the arm covers, forward for far
    // or low balls.
    const float out_x = std::max(std::fabs(reach_x) - 0.20f, 0.0f) * (reach_x < 0.0f ? -1.0f : 1.0f);
    const float lean_roll = std::clamp(-out_x / 0.34f * (1.0f + 0.25f * lunge), -0.95f, 0.95f) * reaching;
    const float lean_yaw = std::clamp(out_x * 0.9f, -0.5f, 0.5f) * reaching;
    const float lean_pitch = (std::clamp(std::max(contact_local.z - 0.32f, 0.0f) / 0.45f, 0.0f, 0.95f) + std::clamp((0.95f - contact_local.y) * 0.9f, 0.0f, 0.45f) - 0.12f * lunge) * reaching;
    // The trunk leans into whatever the legs are doing to the body: the acceleration of the run, smoothed, tilts it the way a pendulum
    // would (atan(a / g)), so a start, a stop or a turn is seen in the torso and not only in the feet.
    const float lateral_pull = accel_x_.update((velocity_x_ - last_velocity_x_) / std::max(dt, 1e-4f), 10.0f, dt);
    const float forward_pull = accel_z_.update((velocity_advance_ - last_velocity_advance_) / std::max(dt, 1e-4f), 10.0f, dt);
    last_velocity_x_ = velocity_x_;
    last_velocity_advance_ = velocity_advance_;
    const float run_roll = std::clamp(-side_x() * 0.6f * std::atan(lateral_pull / base::kGravity) + -side_x() * velocity_x_ * 0.04f, -0.35f, 0.35f);
    const float run_pitch = std::clamp(0.6f * std::atan(forward_pull / base::kGravity), -0.25f, 0.25f);

    // The head is calm: it does not chase the ball's every move. Attention settles on a slowly filtered point (the ball far away, the
    // contact spot once it is close, like a real fixation), is a blend of straight ahead and that point, small differences are
    // ignored, and the direction speeds up and slows down smoothly with a ceiling that is lower still during the stroke.
    const Vec3 ball = rally.ball().position;
    const Vec3 head = body() + Vec3{0.0f, 1.55f, 0.0f};
    const Vec3 ahead = head + Mat3::rotation_y(facing()) * Vec3{0.0f, -0.1f, 2.0f};
    const Vec3 floor_spot = body() + Mat3::rotation_y(facing()) * Vec3{0.0f, 0.45f, 0.9f};
    const float look_down = rest_blend_ * smooth(phase(fatigue, 0.25f, 0.5f));
    const Vec3 point = receiving && eta < 0.5f ? play_.contact : ball;
    if (!started_) focus_ = point;
    focus_ = focus_ + (point - focus_) * smoothing(5.0f, dt);
    const Vec3 watch = ahead + (focus_ - ahead) * (0.62f * (1.0f - 0.5f * rest_blend_));
    const Vec3 gaze_target = watch + (floor_spot - watch) * look_down;
    const Vec3 wanted = (gaze_target - head).normalized();
    if (!started_) gaze_dir_ = wanted;
    const Vec3 gaze_error = wanted - gaze_dir_;
    const float dead = smooth(phase(gaze_error.length(), 0.03f, 0.18f));
    Vec3 gaze_goal = gaze_error * ((look_down > 0.1f ? 3.0f : 4.5f) * dead);
    const float gaze_cap = kGazeSpeed * (1.0f - 0.55f * committed);
    if (gaze_goal.length() > gaze_cap) gaze_goal = gaze_goal.normalized() * gaze_cap;
    gaze_vel_ = gaze_vel_ + (gaze_goal - gaze_vel_) * smoothing(8.0f, dt);
    gaze_dir_ = (gaze_dir_ + gaze_vel_ * dt).normalized();
    gaze_ = head + gaze_dir_ * 3.0f;

    const float approach = receiving ? std::clamp(1.0f - eta / 0.9f, 0.0f, 1.0f) : 0.0f;
    anticipation_ += (approach - anticipation_) * smoothing(6.0f, dt);

    const Vec3 ball_local = to_local(ball);
    const float roll_target = anticipation_ * std::clamp(-ball_local.x * 0.9f, -0.3f, 0.3f);
    roll_ += (roll_target - roll_) * smoothing(8.0f, dt);

    const Vec3 gaze_local = to_local(gaze_);
    const float gaze_yaw = std::atan2(gaze_local.x, std::max(gaze_local.z, 0.1f));

    // Split step: a small hop timed so that the player lands as the opponent makes contact. The jump button and the restless bounce of
    // an overheld stroke ask for the same hop; one asked for in the air goes off from the next touchdown.
    const Swing& rival = rally.swing(opposite(side_));
    const bool opponent_hitting = !receiving && !resting && rally.receiver() != side_ && !rally.receiver_misses();
    const float until_contact = rival.active ? rival.duration - rival.age : eta;
    const float dice = std::fmod(std::fabs(std::sin(static_cast<float>(rally.shots() * 2 + static_cast<unsigned>(side_)) * 12.9898f) * 43758.5453f), 1.0f);
    const float eager = rally.hop_tendency(side_);
    const float split = (0.020f + 0.010f * static_cast<float>(rally.shots() % 3)) * style_.hop_height * (1.0f + 0.5f * eager) * (1.0f - 0.5f * fatigue);
    if (opponent_hitting && split_shot_ != rally.shots() && until_contact < Hop::span(split) && dice < style_.hop_chance + 1.2f * eager) {
        split_shot_ = rally.shots();
        hopper_.ask(split);
    }
    if (rally.jumps(side_) != seen_jumps_) {
        seen_jumps_ = rally.jumps(side_);
        hopper_.ask(kHopHeight * (0.8f + 0.4f * eager) * (1.0f - 0.4f * fatigue));
        stamina_.exert(0.008f);
    }
    if (rally.restless(side_) && !hopper_.busy()) hopper_.ask(kRestlessHeight);
    hop_sample_ = hopper_.update(dt);
    const float hop = hop_sample_.pelvis;
    const bool grounded = !hop_sample_.airborne;

    const Vec3 velocity{velocity_x_, 0.0f, forward_z() * velocity_advance_};
    const float stance = kBaseStance + style_.stance + 0.06f * urgency_ + 0.04f * rest_blend_;
    const Vec3 goal = court_.stand_position(side_) + Vec3{goal_x_, 0.0f, forward_z() * goal_advance_};
    footwork_.update(body(), velocity, facing(), stance, urgency_, goal, lunge_, grounded, dt);

    Posture& posture = posture_;
    // Heels: the foot behind carries less of the weight and rolls onto its toes, the more so the more ready the player is, the further
    // back it is, going backwards, or stretched into a lunge; the dominant (right) foot is always a little more on its toes, and the
    // front foot stays flat. In the air the toes point down.
    const std::array<Vec3, 2> feet_local{to_local(footwork_.foot(0).position), to_local(footwork_.foot(1).position)};
    const float backing = std::clamp(-velocity_advance_ / 0.8f, 0.0f, 1.0f);
    std::array<float, 2> lift{};
    for (std::size_t i = 0; i < 2; ++i) {
        const float behind = std::clamp((feet_local[1 - i].z - feet_local[i].z) / 0.25f, 0.0f, 1.0f);
        const float ready = 0.08f + 0.40f * loaded_ + (i == static_cast<std::size_t>(kRight) ? 0.10f : 0.0f) + 0.25f * backing + 0.30f * lunge;
        const float toes = std::asin(std::min(Hop::kHeelShare * hop_sample_.toes / kHeelLength, 0.9f));
        const float heel = heel_[i].update(std::min(ready * (0.15f + 0.85f * behind) + toes, 0.75f), 14.0f, dt);
        posture.foot_pitch[i] = heel;
        lift[i] = kHeelLength * std::sin(heel);
    }
    for (int i = 0; i < 2; ++i) {
        const Footwork::Foot& foot = footwork_.foot(i);
        const Vec3 local = to_local(foot.position);
        const float side = i == kLeft ? 1.0f : -1.0f;
        const auto which = static_cast<std::size_t>(i);
        posture.feet[which] = {{local.x * kUnit, ankle + (local.y + hop_sample_.feet + lift[which]) * kUnit, local.z * kUnit}, {side * 0.25f, 0.0f, 1.0f}};
        posture.foot_yaw[which] = foot.yaw;
        posture.foot_roll[which] = foot.roll;
    }

    const float unsteady = 0.11f * (1.0f - rally.balance(side_));
    const float low = low_.update(unsteady, unsteady > low_.value() ? 18.0f : 1.6f + 3.0f * (1.0f - fatigue), dt);
    const float low_ball = std::clamp((1.0f - contact_local.y) * 0.5f, 0.0f, 0.18f) * committed;
    const float drop = kDropLimit * std::tanh((0.12f + lead.crouch + 0.02f * anticipation_ + 0.09f * urgency_ + 0.05f * footwork_.landing() + 0.03f * fatigue + style_.crouch + low_ball + bounce + 0.04f * rushed_ + 0.05f * flinch_ + low + 0.05f * lunge + 0.10f * reached_ + 0.12f * failed_) / kDropLimit);

    posture.torso_yaw = torso_yaw_.update(bounded(0.9f * std::tanh((lead.torso_yaw + own_side * std::max(coil.chest - coil.hips - std::fabs(lead.torso_yaw), 0.0f) * coiled) / 0.9f) + lean_yaw + 0.25f * std::clamp(gaze_yaw, -0.8f, 0.8f) + groove.shoulder_yaw * gingado, -1.30f, 1.30f), kBodyOmega, dt);
    posture.torso_pitch = torso_pitch_.update(bounded(0.40f * (1.0f - 0.6f * rest_blend_) - 0.30f * flinch_ + lead.torso_pitch + 0.14f * anticipation_ + 0.16f * urgency_ + 0.10f * fatigue + lean_pitch + run_pitch + groove.wander_pitch * (1.0f - 0.5f * committed), -0.20f, 1.05f), kBodyOmega, dt);
    posture.torso_roll = torso_roll_.update(bounded(roll_ + 0.18f * flinch_ + lean_roll + run_roll + groove.shoulder_roll * gingado + groove.wander_roll * (1.0f - 0.5f * committed), -0.60f, 0.60f), kBodyOmega, dt);
    head_roll_lag_.update(posture.torso_roll, 7.0f, dt);
    head_pitch_lag_.update(posture.torso_pitch, 7.0f, dt);
    posture.head_roll = std::clamp(0.6f * (head_roll_lag_.value() - posture.torso_roll), -0.25f, 0.25f);
    posture.head_pitch = std::clamp(0.5f * (head_pitch_lag_.value() - posture.torso_pitch), -0.25f, 0.25f);
    posture.stretch = stretch_.update(stretch, kBodyOmega, dt);
    posture.hips_yaw = hips_yaw_.update(bounded((0.35f + 0.30f * loaded) * lead.torso_yaw + groove.hip_yaw * gingado + (play_.hand == Hand::Forehand ? -0.22f : 0.22f) * rushed_, -0.90f, 0.90f), kBodyOmega, dt);
    for (float& yaw : posture.foot_yaw) yaw += 0.4f * posture.hips_yaw;
    posture.breath = stamina_.chest();
    posture.shrug = stamina_.shrug() + 0.05f * tension;
    posture.gaze = gaze_local * kUnit;

    const Vec3 feet_middle = (posture.feet[kLeft].target + posture.feet[kRight].target) * 0.5f;
    posture.pelvis = {feet_middle.x * (0.5f + 0.35f * lunge) + (key.shift + groove.hip_slide * gingado) * kUnit, (hop - drop) * kUnit, feet_middle.z * 0.5f + 0.02f * kUnit};

    for (int pass = 0; pass < 4; ++pass) {
        for (int i = 0; i < 2; ++i) {
            const Rig::Leg& leg = rig.legs[static_cast<std::size_t>(i)];
            const auto bind = [&](int joint) { return skeleton.bind_position[static_cast<std::size_t>(joint)]; };
            const float reach_limit = ((bind(leg.lower) - bind(leg.upper)).length() + (bind(leg.foot) - bind(leg.lower)).length()) * 0.985f;
            const Vec3 to_foot = posture.feet[static_cast<std::size_t>(i)].target - (bind(leg.upper) + posture.pelvis);
            const float distance = to_foot.length();
            if (distance > reach_limit) posture.pelvis = posture.pelvis + to_foot * (1.0f - reach_limit / distance);
        }
    }

    // The wrist is not a hinge locked to the stroke table: it cocks back before the contact and snaps through it (forearm turning
    // over, head rolling off the line of the arm), more the harder the player goes, and an unbalanced one swings it out of true.
    const float forward = play_.hand == Hand::Forehand ? 1.0f : -1.0f;
    const float cock = smooth(phase(tau_ + kHandLead, -0.38f, -0.12f)) * (1.0f - smooth(phase(tau_ + kHandLead, -0.12f, 0.0f)));
    const float snap = smooth(phase(tau_ + kHandLead, -0.02f, 0.10f)) * (1.0f - smooth(phase(tau_ + kHandLead, 0.10f, 0.40f)));
    const float engaged = (1.0f - rest_blend_) * smooth(phase(tau_, -0.55f, -0.15f)) * (1.0f - smooth(phase(tau_, 0.25f, 0.65f)));
    const float effort = std::clamp(0.8f * style_.power + 1.0f * (1.0f - rally.balance(side_)) + 0.5f * tension, 0.0f, 1.3f);
    const float wrist = forward * (0.10f + 0.35f * effort) * (snap - 0.6f * cock);
    const float crooked = forward * (0.12f * aggressive + 0.45f * (1.0f - rally.balance(side_))) * engaged;
    const float flex = -0.14f * effort * snap + 0.10f * cock + 0.20f * (1.0f - rally.balance(side_)) * engaged;
    const float deviation = forward * (0.10f * effort * (snap - 0.5f * cock)) + 0.6f * crooked + 0.025f * std::sin(angle + 2.0f) * gingado;
    Mat3 grip = Mat3::rotation_y(key.paddle_yaw + wrist + crooked) * Mat3::rotation_x(-(key.paddle_pitch + flex)) * Mat3::rotation_z(deviation);
    const float flip_target = play_.hand == Hand::Backhand && rest_blend_ < 0.5f ? base::kPi : 0.0f;
    flip_ += (flip_target - flip_) * smoothing(16.0f, dt);
    grip = grip * Mat3::rotation_y(flip_);
    Vec3 handle = key.paddle + grip * Vec3{0.0f, -kGripOffset, 0.0f};
    if (!started_) {
        hand_.snap(handle);
        paddle_turn_.snap(grip);
        elbow_pole_.snap({-0.4f, -0.8f, -0.4f});
    }
    // The stroke clock runs ahead by the spring's lag (2 / omega), so the damped hand still reaches the contact on time.
    handle = hand_.update(handle, kHandOmega, dt);
    grip = paddle_turn_.update(grip, kHandOmega, dt);
    const Vec3 elbow_base = play_.hand == Hand::Backhand && rest_blend_ < 0.5f ? Vec3{-0.1f, -0.9f, -0.3f} : Vec3{-0.4f, -0.8f, -0.4f};
    const Vec3 elbow_wanted = elbow_base + (Vec3{-0.4f, -0.05f, -0.6f} - elbow_base) * std::clamp(tension, 0.0f, 1.0f);
    posture.hands[kRight] = {handle * kUnit, elbow_pole_.update(elbow_wanted, 9.0f, dt)};

    // The free hand stays put relative to the body: it rides the torso, trails it a little, and only opens up when the arm has to stretch.
    const Vec3 calm = ready_key().left_hand;
    const Vec3 pivot{0.0f, 0.80f, 0.0f};
    const Mat3 torso = Mat3::rotation_y(0.7f * posture.torso_yaw) * Mat3::rotation_x(0.7f * posture.torso_pitch) * Mat3::rotation_z(0.7f * posture.torso_roll);
    Vec3 free_hand = calm + (key.left_hand - calm) * (0.3f + 0.7f * rest_blend_);
    free_hand = pivot + torso * (free_hand - pivot) + posture.pelvis * kStandingHeight;
    // The free arm stays almost still, riding the torso at about belly height. It only balances the paddle arm's abrupt moves with a small
    // offset (forward as the paddle is drawn back, the other way through the stroke, a little outward when the body twists hard), never
    // lifts, and when the arm has to reach it goes back or out a little. A hurried stroke lets it drop.
    const Vec3 rest = free_hand;
    const Vec3 swing_offset = handle - ready_key().paddle;
    const Vec3 swing_speed = hand_.velocity();
    const float energy = std::clamp(swing_speed.length() / 5.0f + std::fabs(torso_yaw_.velocity()) / 6.0f + std::fabs(torso_roll_.velocity()) / 4.0f, 0.0f, 1.0f);
    const Vec3 counterweight = Vec3{-0.15f * swing_offset.x, 0.0f, -0.20f * swing_offset.z} - swing_speed * 0.012f + Vec3{(reach_x > 0.0f ? 0.02f : 0.05f) * energy, 0.0f, 0.0f};
    free_hand = free_hand + counterweight * (1.0f - rest_blend_);
    const Vec3 free_shoulder{0.15f, 1.30f, 0.0f};
    const Vec3 away = handle - Vec3{-0.15f, 1.30f, 0.0f};
    const float away_length = std::hypot(away.x, away.z);
    const Vec3 backwards = away_length > 1e-3f ? Vec3{-away.x / away_length, 0.0f, std::min(-away.z / away_length, -0.4f)}.normalized() : Vec3{0.0f, 0.0f, -1.0f};
    const Vec3 see_saw = rest + backwards * 0.22f;
    const Vec3 at_side = rest + Vec3{0.14f, -0.04f, 0.04f};
    const float w_see = std::max(stretch, 0.6f * reached_) * (1.0f - rest_blend_);
    const float w_side = (play_.hand == Hand::Backhand ? 0.5f : 0.0f) * reaching * (1.0f - w_see);
    free_hand = free_hand + (see_saw - free_hand) * w_see + (at_side - free_hand) * w_side;
    free_hand.y -= 0.06f * hurry;
    free_hand.z -= 0.05f * hurry;
    const Vec3 pointing = free_shoulder + (contact_local - free_shoulder).normalized() * 0.45f;
    free_hand = free_hand + (pointing - free_hand) * (0.4f * play_.deep * coiled * (1.0f - rest_blend_));
    Vec3 excursion = free_hand - rest;
    const float travelled = excursion.length();
    if (travelled > 1e-4f) excursion = excursion * (kFreeRange * std::tanh(travelled / kFreeRange) / travelled);
    excursion.y = std::min(excursion.y, kFreeRise);
    free_hand = rest + excursion;
    if (!started_) free_hand_.snap(free_hand);
    free_hand = free_hand_.update(free_hand, kFreeOmega, dt);
    left_hand_.update(Mat3::rotation_y(-facing()) * chest_acceleration_, SpringParams{3.0f, 0.45f, 0.05f, 0.12f, 10.0f, {1.0f, 1.0f, 1.0f}, 1.0f, {1.0f, 1.0f, 1.0f}, {}}, dt);
    free_hand = free_hand + left_hand_.offset();
    const float middle = posture.pelvis.x * kStandingHeight;
    free_hand.x += (std::max(free_hand.x, middle) - free_hand.x) * std::clamp((free_hand.z + 0.1f) / 0.1f, 0.0f, 1.0f);
    const Vec3 between = free_hand - handle;
    const float apart = between.length();
    if (apart < kHandsApart) free_hand = handle + (apart > 1e-3f ? between * (1.0f / apart) : Vec3{1.0f, 0.0f, -0.3f}.normalized()) * kHandsApart;
    posture.hands[kLeft] = {free_hand * kUnit, {0.5f, -0.8f, -0.5f}};
    posture.holds_paddle = true;
    posture.paddle = grip;

    const Mat3 into_body = Mat3::rotation_y(-facing());
    // Soft tissue moves in proportion to how much there is: a flat chest barely stirs, a full one swings.
    const float bust_scale = 0.08f + 1.22f * (1.0f - std::exp(-1.5f * growth(shape.bust)));
    const float glute_scale = 0.35f + 0.95f * (1.0f - std::exp(-1.8f * growth(shape.glutes)));
    // Small accelerations (breathing, the sway) do nothing, a push has to be real to count, and the hardest ones are rounded off.
    const auto condition = [](Vec3 a) {
        const float length = a.length();
        if (length < 1e-4f) return Vec3{};
        const float gate = smooth(phase(length, 5.0f, 16.0f));
        return a * (gate * 38.0f * std::tanh(length / 38.0f) / length);
    };
    const Vec3 chest_push = condition(into_body * chest_acceleration_);
    const Vec3 pelvis_push = condition(into_body * pelvis_acceleration_);
    const SpringParams bust{2.6f, 0.24f, 0.022f * bust_scale, 0.16f * bust_scale, 7.0f, {0.8f, 1.2f, 1.0f}, 0.30f, {0.9f, 1.25f, 1.0f}, {0.0f, -0.004f * bust_scale, 0.0f}};
    const SpringParams glute{3.0f, 0.45f, 0.026f * glute_scale, 0.26f * glute_scale, 16.0f, {0.9f, 1.2f, 0.8f}, 0.6f, {0.85f, 1.2f, 1.0f}, {0.0f, -0.003f * glute_scale, 0.0f}};
    SpringParams params[4] = {bust, bust, glute, glute};
    params[1].frequency = 2.75f;
    params[3].frequency = 3.2f;
    if (skirt_on_) {
        for (std::size_t i = 2; i < 4; ++i) {
            params[i].frequency *= kSkirtSoftness;
            params[i].damping *= kSkirtSoftness;
            params[i].gain *= 1.0f / kSkirtSoftness;
            params[i].limit *= 1.0f / kSkirtSoftness;
            params[i].follow *= kSkirtSoftness;
        }
    }
    for (std::size_t i = 0; i < soft_.size() && bounce_; ++i) {
        soft_[i].update(i < 2 ? chest_push : pelvis_push, params[i], dt);
        posture.soft[i] = soft_[i].offset() * kUnit;
    }

    pose_ = solve_pose(skeleton, rig, posture);
    if (skirt_on_) {
        SkirtBody worn;
        worn.pelvis = pose_.pelvis;
        worn.hips_turn = pose_.hips_turn;
        worn.hips = pose_.hip;
        worn.knees = pose_.knee;
        worn.thighs = pose_.thigh;
        worn.glutes = {posture.soft[2], posture.soft[3]};
        worn.width = hip_span(shape.silhouette, shape.glutes);
        worn.back = 1.0f + 0.5f * cheek_projection(shape.glutes);
        worn.thighs_girth = 1.0f + kSkirtThighMargin * thigh_growth(shape.legs, shape.glutes);
        if (started_) {
            worn.shift = Mat3::rotation_y(-facing()) * (body() - last_body_);
            worn.spin = facing() - last_facing_;
            if (worn.shift.length() > 0.5f) skirt_.reset();
        }
        if (!bounce_) skirt_.reset();
        skirt_.update(worn, dt);
    }
    last_body_ = body();
    last_facing_ = facing();

    const Mat3 into_world = Mat3::rotation_y(facing());
    const Vec3 chest_now = body() + into_world * (pose_.chest * kStandingHeight);
    const Vec3 pelvis_now = body() + into_world * (pose_.pelvis * kStandingHeight);
    chest_history_ = {chest_now, chest_history_[0], chest_history_[1]};
    pelvis_history_ = {pelvis_now, pelvis_history_[0], pelvis_history_[1]};
    history_ = std::min(history_ + 1, 3);
    if (history_ >= 3 && dt > 1e-5f) {
        const auto accelerate = [&](const std::array<Vec3, 3>& h) {
            Vec3 a = (h[0] - h[1] * 2.0f + h[2]) * (1.0f / (dt * dt));
            const float length = a.length();
            return length > 80.0f ? a * (80.0f / length) : a;
        };
        chest_acceleration_ = accelerate(chest_history_);
        pelvis_acceleration_ = accelerate(pelvis_history_);
    }

    started_ = true;
}

}
