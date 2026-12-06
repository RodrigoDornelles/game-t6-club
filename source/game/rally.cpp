#include "t6club/game/rally.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "t6club/game/behavior/temperament.hpp"

namespace T6::game {

namespace {

using base::Vec3;

constexpr float kStep = 1.0f / 240.0f;
constexpr float kServeWait = 1.6f;
// How long a ball that went past a remote player waits for their stroke or their point before the point is called without them.
constexpr float kRemoteGrace = 2.0f;
constexpr float kRestTime = 4.5f;
constexpr float kHitHeight = 1.15f;
constexpr float kReach = 0.35f;

constexpr float kReaction = 0.12f;
constexpr float kDecidedReaction = 0.06f;
constexpr float kRunSpeed = 2.4f;
constexpr float kArmReach = 0.30f;
constexpr float kExtraStep = 0.12f;
constexpr float kCourtReach = 1.3f;
constexpr float kRecoverSpeed = 2.4f;
constexpr float kRecoveryDelay = 0.15f;
constexpr float kBalanceRecovery = 0.9f;
constexpr float kClumsyBase = 0.012f;
constexpr float kClumsyHard = 0.030f;
constexpr float kClumsyUnsteady = 0.050f;
constexpr float kJumpCooldown = 0.28f;
constexpr float kTendencyReach = 0.32f;
constexpr float kAdvanceSpeed = 2.0f;
constexpr float kLeanOver = 0.45f;
constexpr float kChordTime = 0.12f;
constexpr float kChargeLead = 0.25f;

constexpr float kTableRestitution = 0.90f;
constexpr float kTableFriction = 0.28f;
constexpr float kFloorRestitution = 0.55f;
constexpr float kMagnus = 0.0023f;
constexpr float kDrag = 0.045f;

struct Profile {
    float flight;
    float depth;
    float spin;
};

// Topspin is hit fast and deep, backspin slow and short, sidespin in between.
constexpr Profile profile_of(Spin spin) {
    switch (spin) {
        case Spin::Topspin: return {0.44f, 1.05f, 420.0f};
        case Spin::Backspin: return {0.62f, 0.62f, 300.0f};
        case Spin::Sidespin: return {0.52f, 0.90f, 330.0f};
    }
    return {};
}

constexpr std::array<Shot, 10> kPlays{{
    {Spin::Topspin, Direction::Cross},
    {Spin::Topspin, Direction::Parallel},
    {Spin::Backspin, Direction::Parallel},
    {Spin::Topspin, Direction::InsideOut},
    {Spin::Sidespin, Direction::Cross},
    {Spin::Backspin, Direction::Cross},
    {Spin::Topspin, Direction::Cross},
    {Spin::Sidespin, Direction::InsideOut},
    {Spin::Topspin, Direction::Parallel},
    {Spin::Backspin, Direction::InsideOut},
}};

constexpr std::array<unsigned, 5> kPointLengths{5, 9, 13, 7, 16};

float side_sign(Side side) { return side == Side::Home ? -1.0f : 1.0f; }
float left_of(Side side) { return side == Side::Home ? 1.0f : -1.0f; }

}

void Rally::roll_characters() {
    for (std::size_t i = 0; i < 2; ++i) {
        personality_[i] = 0.2f + 0.6f * random();
        aggression_[i] = personality_[i];
        honesty_[i] = 0.35f + 0.6f * random();
        fairplay_[i] = honesty_[i];
        tendency_[i] = {(random() - 0.5f) * 0.9f, (random() - 0.4f) * 0.6f};
    }
}

void Rally::reseed(unsigned seed) {
    seed_ = seed * 2654435761u ^ kDefaultSeed;
    if (seed_ == 0) seed_ = kDefaultSeed;
    roll_characters();
}

Rally::Rally(const Court& court) : court_{court} {
    roll_characters();
    planned_ = kPlays[plays_++ % kPlays.size()];
    serve_ready();
}

float Rally::default_depth() const { return std::fabs(court_.stand_position(Side::Home).z) - kReach; }

void Rally::serve_ready() {
    phase_ = Phase::Serving;
    receiver_ = server_;
    meet_depth_ = default_depth();
    ball_ = {{0.20f, kHitHeight, side_sign(server_) * meet_depth_}, {}, {}};
    countdown_ = kServeWait;
    since_hit_ = 10.0f;
    misses_ = false;
    fault_ = false;
    swing_ = {};
    charging_ = {};
    charge_ = {};
    incoming_dead_ = false;
    for (Side side : kSides) plan_[index_of(side)] = control_[index_of(side)] == Control::Bot ? choose_move(side) : 0;
    body_checked_ = false;
    net_touched_ = false;
    since_plane_ = 0.0f;
    shots_in_point_ = 0;
    point_length_ = kPointLengths[points_ % kPointLengths.size()];
    predict();
}

void Rally::fly(Ball& ball, float dt) const {
    const Vec3 magnus = ball.spin.cross(ball.velocity) * kMagnus;
    const Vec3 drag = ball.velocity * (-kDrag * ball.velocity.length());
    const Vec3 acceleration = Vec3{0.0f, -kGravity, 0.0f} + magnus + drag;
    ball.velocity = ball.velocity + acceleration * dt;
    ball.position = ball.position + ball.velocity * dt;
}

// Coulomb friction at the contact point of a solid sphere: a ball skidding forward on topspin is dragged forward, backspin brakes it.
bool Rally::collide(Ball& ball) const {
    const float rest = court_.surface_height + kBallRadius;
    const bool over_table = std::fabs(ball.position.x) <= court_.width * 0.5f && std::fabs(ball.position.z) <= court_.length * 0.5f;

    if (over_table && ball.position.y <= rest && ball.velocity.y < 0.0f) {
        ball.position.y = rest;
        const float impact = -ball.velocity.y;
        ball.velocity.y = impact * kTableRestitution;

        const float slip_x = ball.velocity.x + ball.spin.z * kBallRadius;
        const float slip_z = ball.velocity.z - ball.spin.x * kBallRadius;
        const float slip = std::hypot(slip_x, slip_z);
        if (slip > 1e-4f) {
            const float push = std::min(slip * (2.0f / 7.0f), kTableFriction * (1.0f + kTableRestitution) * impact);
            const float dx = -slip_x / slip * push;
            const float dz = -slip_z / slip * push;
            ball.velocity.x += dx;
            ball.velocity.z += dz;
            ball.spin.x -= 2.5f * dz / kBallRadius;
            ball.spin.z += 2.5f * dx / kBallRadius;
        }
        return true;
    }

    if (ball.position.y <= kBallRadius && ball.velocity.y < 0.0f) {
        ball.position.y = kBallRadius;
        ball.velocity.y = std::fabs(ball.velocity.y) * kFloorRestitution;
        if (ball.velocity.y < 0.4f) ball.velocity.y = 0.0f;
        ball.velocity.x *= 0.8f;
        ball.velocity.z *= 0.8f;
        ball.spin = ball.spin * 0.5f;
    }
    return false;
}

bool Rally::step_ball(Ball& ball, float dt) const {
    const float before = ball.position.z;
    fly(ball, dt);
    collide(ball);

    bool net = false;
    const float net_top = court_.surface_height + court_.net_height + kBallRadius;
    if (before * ball.position.z < 0.0f && std::fabs(ball.position.x) <= court_.width * 0.5f + court_.net_overhang && ball.position.y < net_top &&
        ball.position.y > court_.surface_height - 0.02f) {
        ball.position.z = before;
        ball.velocity.z *= -0.12f;
        ball.velocity.x *= 0.3f;
        ball.velocity.y *= 0.3f;
        net = true;
    }

    if (ball.position.y <= kBallRadius + 1e-4f && ball.velocity.y == 0.0f) {
        const float slow = std::max(0.0f, 1.0f - 2.0f * dt);
        ball.velocity.x *= slow;
        ball.velocity.z *= slow;
    }
    return net;
}


// A shot is good when its first bounce is on the far half of the table and it does not touch the net on the way.
bool Rally::lands_on_table(Ball ball, Side target) const {
    const float toward = side_sign(target);
    const float net_top = court_.surface_height + court_.net_height + kBallRadius;
    for (float elapsed = 0.0f; elapsed < 2.5f; elapsed += kStep) {
        const float before = ball.position.z;
        fly(ball, kStep);
        if (before * ball.position.z < 0.0f && ball.position.y < net_top && std::fabs(ball.position.x) <= court_.width * 0.5f + court_.net_overhang) return false;
        if (collide(ball)) return ball.position.z * toward > 0.0f;
        if (ball.position.y <= kBallRadius + 1e-3f) return false;
    }
    return false;
}

float Rally::random() {
    seed_ ^= seed_ << 13;
    seed_ ^= seed_ >> 17;
    seed_ ^= seed_ << 5;
    return static_cast<float>(seed_ & 0xFFFFFF) / static_cast<float>(0x1000000);
}

float Rally::center_x(Side side) const { return -left_of(side) * kTendencyReach * tendency_[index_of(side)].x; }

// Where a player standing around will be `ahead` seconds from now: drifting back to their own centre after their last shot.
float Rally::expected_x(Side side, float ahead) const {
    const std::size_t i = index_of(side);
    const float recovered = std::max(0.0f, clock_ + ahead - hit_time_[i] - kRecoveryDelay) * kRecoverSpeed;
    const float center = center_x(side);
    const float gap = stand_x_[i] - center;
    return center + (gap > 0.0f ? std::max(0.0f, gap - recovered) : std::min(0.0f, gap + recovered));
}

// How freely a player moves: balance and a recent hard or dirty shot slow them, a few hops before the ball make them quicker.
float Rally::agility(Side side) const {
    const std::size_t i = index_of(side);
    return (0.5f + 0.5f * balance_[i]) * (1.0f - 0.5f * slow_[i]) * (1.0f + 0.3f * hop_tendency_[i]);
}

// A swing is only as good as the body that carries it: the receiver recovers toward their centre after their own shot, needs a moment
// to read the new one (longer when off balance), then runs at a ceiling speed (lower when off balance) to stand where the forehand or
// the backhand wants the ball. What the legs could not cover is stretched for with the arm and the torso: up to a comfortable reach it
// is free, beyond that the stroke suffers, and a ball that ends up on top of the body is as awkward as one far away.
float Rally::reach_stretch(Side receiver, float target_x, float time, float& strain, bool decided) const {
    const float sx = left_of(receiver);
    const float from = expected_x(receiver, 0.0f);

    const float forehand = std::clamp(target_x + sx * 0.30f, -kCourtReach, kCourtReach);
    const float backhand = std::clamp(target_x - sx * 0.10f, -kCourtReach, kCourtReach);
    const float ideal = std::fabs(forehand - from) <= std::fabs(backhand - from) ? forehand : backhand;

    const float reaction = reaction_time(receiver, decided);
    // With time to spare the player takes one more step, which is worth a little more ground than the run alone.
    const float run = kRunSpeed * agility(receiver) * std::max(0.0f, time - reaction) + kExtraStep * std::clamp((time - reaction - 0.30f) / 0.30f, 0.0f, 1.0f);
    const float arrive = from + std::clamp(ideal - from, -run, run);
    strain = std::fabs(ideal - arrive);

    const float close = std::fabs(sx * (target_x - arrive));
    const float cramped = strain > 0.02f ? std::max(0.0f, 0.12f - close) * 2.0f : 0.0f;
    return std::max(0.0f, strain - kArmReach) + cramped;
}

// The same for how far the player must come in: a ball that dies next to the net is reached by running in and leaning over the table.
float Rally::depth_stretch(Side receiver, float meet_depth, float time, bool decided) const {
    const std::size_t i = index_of(receiver);
    const float stand = std::fabs(court_.stand_position(receiver).z);
    const float need = stand - (meet_depth + kReach) - (0.05f + 0.25f * tendency_[i].z);
    const float reaction = reaction_time(receiver, decided);
    const float cover = kAdvanceSpeed * agility(receiver) * std::max(0.0f, time - reaction) + kLeanOver;
    return std::max(0.0f, need - cover);
}

// A player who already knows how the next ball will be hit (a bot always does, a person once the stroke is chosen or the button is
// held) gets going sooner: what the legs can cover is computed with the shorter reaction.
void Rally::settle_decided() {
    if (known_ || phase_ != Phase::Live || !decided(receiver_)) return;
    known_ = true;
    stretch_ = early_stretch_;
    strain_ = early_strain_;
}

float Rally::run_speed(Side side) const { return kRunSpeed * agility(side); }

float Rally::advance_speed(Side side) const { return kAdvanceSpeed * agility(side); }

float Rally::reaction(Side side) const { return reaction_time(side, decided(side)); }

float Rally::reaction_time(Side side, bool decided) const {
    const std::size_t i = index_of(side);
    return kReaction + 0.15f * (1.0f - balance_[i]) - 0.04f * hop_tendency_[i] - (decided ? kDecidedReaction : 0.0f);
}

float Rally::swing_length(const Move& move, Side side) const {
    return kSwingTime * move.swing * (0.9f + 0.5f * aggression(side)) + (move.chord.hold ? kChargeLead : kChordTime * static_cast<float>(move.chord.taps - 1));
}

void Rally::begin_swing(Side side, float duration) {
    const std::size_t i = index_of(side);
    swing_[i] = {true, 0.0f, duration};
    if (reporting_ && control_[i] == Control::Human) swing_report_ = SwingReport{static_cast<std::uint8_t>(plan_[i]), duration, charge_used_[i]};
}

void Rally::set_control(Side side, Control control) {
    const std::size_t i = index_of(side);
    if (control_[i] == control) return;
    control_[i] = control;
    charging_[i] = false;
    charge_[i] = 0.0f;
    queued_[i] = false;
    if (phase_ != Phase::Live || receiver_ != side || swing_[i].active) return;

    if (control != Control::Bot) {
        bot_pressed_ = true;
        plan_[i] = 0;
        return;
    }
    plan_[i] = choose_move(side);
    const Move& move = kMoves[plan_[i]];
    planned_.spin = move.spin;
    bot_swing_ = swing_length(move, side);
    intent_error_ = 0.0f;
    bot_pressed_ = false;
}

float Rally::clumsiness(Side side, const Move& move) const {
    return kClumsyBase + kClumsyHard * move.difficulty + kClumsyUnsteady * (1.0f - balance_[index_of(side)]);
}

bool Rally::commit(Side side, Chord chord, float charge) {
    const std::size_t i = index_of(side);
    if (phase_ != Phase::Live || receiver_ != side || swing_[i].active || queued_[i]) return false;
    const std::size_t picked = move_for(chord);
    if (strict_ && control_[i] == Control::Human && meeting_.time + clumsiness(side, kMoves[picked]) > kSwingTime * kMoves[picked].swing) return false;
    plan_[i] = picked;
    charge_used_[i] = charge;
    charging_[i] = false;
    charge_[i] = 0.0f;
    planned_.spin = kMoves[plan_[i]].spin;

    const Move& move = kMoves[plan_[i]];
    const float duration = kSwingTime * move.swing;
    const float late = clumsiness(side, move);
    if (meeting_.time + late > duration) {
        queued_[i] = true;
        queued_duration_[i] = duration;
        queued_late_[i] = late;
        return true;
    }
    begin_swing(side, std::max(meeting_.time + late, kQuickest * duration));
    return true;
}

void Rally::jump(Side side) {
    const std::size_t i = index_of(side);
    if (since_jump_[i] < kJumpCooldown) return;
    since_jump_[i] = 0.0f;
    ++jumps_[i];
    hop_tendency_[i] = std::min(1.0f, hop_tendency_[i] + 0.2f);
}

void Rally::set_charge(Side side, bool charging, float level, Chord chord, bool restless) {
    const std::size_t i = index_of(side);
    charging_[i] = charging;
    charge_[i] = charging ? level : 0.0f;
    charge_chord_[i] = chord;
    restless_[i] = charging && restless;
}

void Rally::set_tendency(Side side, float x, float z) { tendency_[index_of(side)] = {std::clamp(x, -1.0f, 1.0f), std::clamp(z, -1.0f, 1.0f)}; }

float Rally::heft(Side side) const {
    const std::size_t i = index_of(side);
    const Move* move = nullptr;
    float charge = 0.0f;
    if (swing_[i].active || queued_[i]) {
        move = &kMoves[plan_[i]];
        charge = charge_used_[i];
    } else if (charging_[i]) {
        move = &kMoves[move_for(charge_chord_[i])];
        charge = charge_[i];
    } else if (control_[i] == Control::Bot && phase_ == Phase::Live && receiver_ == side) {
        move = &kMoves[plan_[i]];
        charge = 0.5f;
    }
    if (!move) return 0.0f;
    const float drive = std::clamp((1.15f - move->speed) / 0.45f, 0.0f, 1.0f);
    const float wound = move->chord.hold ? 0.6f + 0.4f * charge : 1.0f;
    return move->dead ? 0.12f : std::max(0.1f, drive * wound);
}

Window Rally::window(Side side) const {
    if (swing_[index_of(side)].active || queued_[index_of(side)]) return Window::Busy;
    if (phase_ == Phase::Live && receiver_ == side && meeting_.time > 0.02f) return Window::Near;
    return Window::Far;
}

void Rally::set_aggression(Side side, float value) {
    const std::size_t i = index_of(side);
    personality_[i] = aggression_[i] = std::clamp(value, 0.0f, 1.0f);
    reaction_[i] = 0.0f;
    pinned_[i] = true;
}

void Rally::drift_moods() {
    for (std::size_t i = 0; i < 2; ++i) {
        antigame_[i] *= 0.60f;
        grudge_[i] *= 0.80f;
        fairplay_[i] += (0.5f - fairplay_[i]) * 0.12f;
        dead_streak_[i] = 0;
        if (control_[i] != Control::Bot) {
            aggression_[i] += (0.5f - aggression_[i]) * 0.10f;
            continue;
        }
        tendency_[i].x = std::clamp(tendency_[i].x + (random() - 0.5f) * 0.3f, -0.8f, 0.8f);
        tendency_[i].z = std::clamp(tendency_[i].z + (random() - 0.5f) * 0.3f, -0.6f, 0.7f);
        if (pinned_[i]) continue;
        personality_[i] = std::clamp(personality_[i] + (random() - 0.5f) * 0.12f, 0.1f, 0.9f);
        aggression_[i] = std::clamp(aggression_[i] + (personality_[i] - aggression_[i]) * 0.3f + (random() - 0.5f) * 0.35f, 0.05f, 0.97f);
    }
}

void Rally::finish_point() {
    remote_wait_ = 0.0f;
    queued_ = {};
    drift_moods();
    phase_ = Phase::Resting;
    countdown_ = kRestTime;
    point_winner_ = fault_ ? receiver_ : opposite(receiver_);
    ++points_;
    if (reporting_ && control_[index_of(receiver_)] == Control::Human) point_report_ = point_winner_ == receiver_;
}

void Rally::restart(Side server) {
    server_ = server;
    halted_ = false;
    serve_ready();
}

void Rally::body_hit() {
    last_event_ = {receiver_, Contact::Body};
    ++events_;
    ball_.velocity = {(random() - 0.5f) * 1.6f, 1.2f + random(), -side_sign(receiver_) * (0.6f + 0.8f * random())};
    ball_.spin = {};
    finish_point();
}

// Launch velocity that lands on `landing` after `flight` seconds once spin and drag have bent the path.
Vec3 Rally::aim_velocity(Vec3 from, Vec3 spin, Vec3 landing, float flight) const {
    const float rest = court_.surface_height + kBallRadius;
    Vec3 v{(landing.x - from.x) / flight, (rest - from.y + 0.5f * kGravity * flight * flight) / flight, (landing.z - from.z) / flight};

    for (int pass = 0; pass < 10; ++pass) {
        Ball ball{from, v, spin};
        float elapsed = 0.0f;
        Vec3 down = ball.position;
        float before = ball.position.y;
        bool landed = false;
        while (elapsed < 2.0f) {
            before = ball.position.y;
            const Vec3 last = ball.position;
            fly(ball, kStep);
            elapsed += kStep;
            if (ball.velocity.y < 0.0f && ball.position.y <= rest) {
                const float f = (before - rest) / std::max(before - ball.position.y, 1e-6f);
                down = last + (ball.position - last) * f;
                elapsed -= kStep * (1.0f - f);
                landed = true;
                break;
            }
        }
        if (!landed) break;

        const float ex = landing.x - down.x;
        const float ez = landing.z - down.z;
        v.x += ex / std::max(elapsed, 0.2f);
        v.z += ez / std::max(elapsed, 0.2f);
        v.y += (flight - elapsed) * kGravity * 0.5f;
        if (std::hypot(ex, ez) < 0.01f && std::fabs(flight - elapsed) < 0.01f) break;
    }
    return v;
}

// The receiver meets the ball just after the top of its bounce, so players stand deeper for fast topspin and step in for short backspin.
float Rally::choose_meeting_depth(Ball ball) const {
    bool bounced = false;
    float elapsed = 0.0f;
    float after_apex = -1.0f;
    while (elapsed < 3.0f) {
        const float before = ball.velocity.y;
        fly(ball, kStep);
        if (collide(ball) && before < 0.0f) bounced = true;
        elapsed += kStep;
        if (bounced && ball.velocity.y <= 0.0f && after_apex < 0.0f) after_apex = 0.0f;
        if (after_apex >= 0.0f) {
            after_apex += kStep;
            if (after_apex >= 0.05f) break;
        }
    }
    return std::fabs(ball.position.z);
}

// A bot picks what to play by taste, then by mood: aggression leans it toward hard strokes, a calm bot prefers safe dead balls, and a
// dirty stroke is only on the table when its dishonesty or its grudge against dirty play (antigame) outweighs its honesty.
std::size_t Rally::choose_move(Side side) {
    const std::size_t i = index_of(side);
    const float appetite = std::clamp(0.55f * (1.0f - honesty_[i]) + 0.9f * grudge_[i], 0.0f, 1.2f);
    std::array<float, kMoveCount> weight{};
    float total = 0.0f;
    for (std::size_t m = 0; m < kMoveCount; ++m) {
        const Move& move = kMoves[m];
        float w = move.taste * std::max(0.15f, 1.0f + 1.6f * (aggression_[i] - 0.5f) * move.aggression * 2.0f);
        if (dirty(move)) w *= std::clamp(0.04f + 1.2f * appetite * appetite, 0.0f, 1.6f);
        else if (move.dead) w *= 0.6f + 0.8f * (1.0f - aggression_[i]);
        weight[m] = w;
        total += w;
    }
    float pick = random() * total;
    for (std::size_t m = 0; m < kMoveCount; ++m) {
        pick -= weight[m];
        if (pick <= 0.0f) return m;
    }
    return 0;
}

// The corner the receiver can reach least, among the spots a shot could land on.
Rally::Target Rally::hardest_target(Side receiver, float flight) const {
    const float half = court_.width * 0.5f;
    Target best{0.0f, 1.05f};
    float best_score = -1.0f;
    for (float depth : {1.05f, 1.30f}) {
        const float meet = std::clamp(depth + 0.4f, 1.55f, 2.55f);
        const float time = flight + 0.30f;
        for (int step = -5; step <= 5; ++step) {
            const float x = 0.19f * static_cast<float>(step) * half;
            float strain = 0.0f;
            const float score = reach_stretch(receiver, x, time, strain, true) + depth_stretch(receiver, meet, time, true) + strain + 0.2f * std::fabs(x - expected_x(receiver, flight));
            if (score > best_score) {
                best_score = score;
                best = {x, depth};
            }
        }
    }
    return best;
}

// What playing a stroke does to the player: their meters, their balance and their speed. Dead balls played one after another build a
// streak, and a dirty stroke played on top of it is multiplied by it.
void Rally::apply_move(Side hitter, const Move& move, float clean) {
    const std::size_t h = index_of(hitter);
    const std::size_t t = index_of(opposite(hitter));
    const bool dirt = dirty(move);
    const float streak = dirt ? 1.0f + 0.8f * static_cast<float>(std::min(dead_streak_[h], 3)) : 1.0f;

    if (!pinned_[h]) aggression_[h] = std::clamp(aggression_[h] + move.aggression * streak * (control_[h] == Control::Bot ? 0.35f : 1.0f), 0.0f, 1.0f);
    fairplay_[h] = std::clamp(fairplay_[h] + move.fairplay * (dirt ? streak : 1.0f), 0.0f, 1.0f);
    antigame_[h] = std::clamp(antigame_[h] + move.antigame * streak, 0.0f, 1.0f);
    if (dirt) grudge_[t] = std::clamp(grudge_[t] + 0.6f * move.antigame * streak, 0.0f, 1.0f);

    if (move.dead && !dirt) ++dead_streak_[h];
    else dead_streak_[h] = 0;

    balance_[h] = std::max(0.0f, balance_[h] - move.balance * clean);
    slow_[h] = std::max(slow_[h], move.slow);
    last_move_[h] = plan_[h];
    last_mover_ = hitter;
    ++moves_;
}

void Rally::strike(Contact quality) {
    const Side hitter = receiver_;
    const std::size_t h = index_of(hitter);
    const Side target_side = opposite(receiver_);
    const std::size_t t = index_of(target_side);
    const Move& move = kMoves[plan_[h]];
    Shot shot = planned_;
    shot.spin = move.spin;
    Profile profile = profile_of(shot.spin);
    const Vec3 from = ball_.position;
    const float half = court_.width * 0.5f;
    const float sign_of_ball = from.x >= 0.0f ? 1.0f : -1.0f;

    const Style own = style_for({aggression_[h], 0.5f, 0.0f});
    const float power = std::clamp(own.power, 0.0f, 1.0f);
    const bool plain_double = !move.chord.hold && move.chord.taps == 2 && move.chord.dir == Dir::None;
    const bool prepared = hop_tendency_[h] >= 0.2f;
    float clean = 1.0f;
    float antigame_extra = 0.0f;
    if (plain_double) {
        if (prepared) clean = 0.5f;
        else antigame_extra = 0.05f;
    }

    const bool human_next = control_[t] != Control::Bot;
    const bool finishing = shots_in_point_ + 1 >= point_length_ && !human_next;

    float flight = profile.flight * move.speed * (1.0f - 0.10f * power) * (plain_double && prepared ? 0.94f : 1.0f);
    float depth = profile.depth;
    float amount = profile.spin * move.spin_gain * own.spin;
    if (move.chord.hold) {
        flight *= 1.0f - 0.12f * charge_used_[h];
        amount *= 0.8f + 0.4f * charge_used_[h];
    }

    Aim aim = move.aim;
    if (finishing && !move.dead && aim != Aim::Hardest) aim = Aim::Wide;
    const float opponent_x = expected_x(target_side, flight);
    float target_x = 0.0f;
    switch (aim) {
        case Aim::Balanced:
        case Aim::Deep:
        case Aim::Short:
            switch (shot.direction) {
                case Direction::Cross: target_x = -sign_of_ball * 0.62f * half; break;
                case Direction::Parallel: target_x = sign_of_ball * 0.60f * half; break;
                case Direction::InsideOut: target_x = std::fabs(from.x) < 0.45f * half ? sign_of_ball * 0.78f * half : -sign_of_ball * 0.15f * half; break;
            }
            break;
        case Aim::Left: target_x = left_of(hitter) * 0.66f * half; break;
        case Aim::Right: target_x = -left_of(hitter) * 0.66f * half; break;
        case Aim::Wide: target_x = (opponent_x >= 0.0f ? -1.0f : 1.0f) * 0.92f * half; break;
        case Aim::Net: target_x = (opponent_x >= 0.0f ? -1.0f : 1.0f) * 0.45f * half; break;
        case Aim::Hardest: {
            const Target hard = hardest_target(target_side, flight);
            target_x = hard.x;
            depth = hard.depth;
            break;
        }
    }
    if (aim == Aim::Deep) depth = 1.30f;
    if (aim == Aim::Short) depth = 0.58f;
    if (aim == Aim::Net) depth = 0.45f;
    if (aim == Aim::Wide && move.dead) depth = 0.75f;
    if (!move.dead) target_x = std::clamp(target_x * (1.0f + 0.35f * power), -0.96f * half, 0.96f * half);

    bool sink = false;
    float wobble = 0.0f;
    if (quality == Contact::Good) {
        flight *= 1.0f + 0.06f * random();
        amount *= 0.85f;
        wobble = (random() - 0.5f) * 0.20f;
    } else if (quality == Contact::Poor) {
        const float r = random();
        if (r < 0.4f) {
            shot.spin = Spin::Backspin;
            flight = 0.95f;
            depth = 0.80f;
            amount = profile_of(Spin::Backspin).spin * 0.6f;
        } else if (r < 0.7f) {
            sink = true;
        } else {
            depth = 1.9f;
            flight = 0.50f;
        }
    }
    target_x += wobble;

    const Vec3 landing{target_x, court_.surface_height + kBallRadius, side_sign(target_side) * depth};
    Vec3 heading = landing - from;
    heading.y = 0.0f;
    heading = heading.normalized();
    const Vec3 topspin_axis = Vec3{0.0f, 1.0f, 0.0f}.cross(heading);
    const float curve = move.aim == Aim::Right ? -1.0f : move.aim == Aim::Left ? 1.0f : (shots_ % 2 == 0) ? 1.0f : -1.0f;

    Vec3 spin{};
    switch (shot.spin) {
        case Spin::Topspin: spin = topspin_axis * amount; break;
        case Spin::Backspin: spin = topspin_axis * -amount; break;
        case Spin::Sidespin: spin = Vec3{0.0f, curve * amount, 0.0f} + topspin_axis * 140.0f; break;
    }

    ball_.velocity = aim_velocity(from, spin, landing, flight);
    if (sink) ball_.velocity.y *= 0.45f;
    const HitReport trajectory{static_cast<std::uint8_t>(plan_[h]), quality, charge_used_[h], from, landing.x, landing.z, flight, spin, sink};
    ball_.spin = spin;
    incoming_dead_ = move.dead && quality != Contact::Poor;
    land(hitter, quality, clean, antigame_extra, shot.spin, 0.0f);
    if (reporting_ && control_[h] == Control::Human) hit_report_ = trajectory;
}

// Everything a stroke leaves behind once the ball is on its way, whoever played it: the meters, the next receiver's chances and the
// events for the sounds. `lag` is how long the ball has already been flying when it is known here.
void Rally::land(Side hitter, Contact quality, float clean, float antigame_extra, Spin played, float lag) {
    const std::size_t h = index_of(hitter);
    const Side target_side = opposite(hitter);
    const std::size_t t = index_of(target_side);
    const Move& move = kMoves[plan_[h]];
    const Style own = style_for({aggression_[h], 0.5f, 0.0f});
    const float power = std::clamp(own.power, 0.0f, 1.0f);
    const bool human_next = control_[t] != Control::Bot;

    stand_x_[h] = std::clamp(ball_.position.x, -kCourtReach, kCourtReach);
    hit_time_[h] = clock_;
    receiver_ = target_side;
    phase_ = Phase::Live;
    since_hit_ = 0.0f;
    countdown_ = 0.0f;
    ++shots_;
    ++shots_in_point_;

    const bool scripted = shots_in_point_ >= point_length_ && !human_next;
    fault_ = !lands_on_table(ball_, receiver_);
    misses_ = scripted || fault_;
    for (float flown = 0.0f; flown < lag; flown += kStep) step_ball(ball_, kStep);
    since_hit_ = lag;
    float reaction = -0.30f * power + (quality == Contact::Poor ? 0.35f : quality == Contact::Good ? 0.10f : 0.0f) + (played == Spin::Backspin ? 0.15f : 0.0f);
    reaction_[t] = control_[t] == Control::Bot ? std::clamp(reaction, -0.35f, 0.45f) : 0.0f;

    apply_move(hitter, move, clean);
    antigame_[h] = std::clamp(antigame_[h] + antigame_extra, 0.0f, 1.0f);

    plan_[t] = human_next ? 0 : choose_move(target_side);
    const Move& next_move = kMoves[plan_[t]];
    planned_ = kPlays[plays_++ % kPlays.size()];
    planned_.spin = next_move.spin;
    const Style next = style_for({aggression(target_side), 0.5f, 0.0f});
    const float raw_depth = choose_meeting_depth(ball_);
    meet_depth_ = incoming_dead_ ? std::clamp(raw_depth, 0.35f, 1.6f) : std::clamp(std::clamp(raw_depth, 1.55f, 2.55f) + next.meet_shift - 0.20f * tendency_[t].z, 1.45f, 2.75f);
    predict();
    float strain = 0.0f;
    float early_strain = 0.0f;
    const float lateral = reach_stretch(receiver_, meeting_.point.x, meeting_.time, strain, false);
    const float in = depth_stretch(receiver_, meet_depth_, meeting_.time, false);
    early_stretch_ = reach_stretch(receiver_, meeting_.point.x, meeting_.time, early_strain, true) + depth_stretch(receiver_, meet_depth_, meeting_.time, true);
    early_strain_ = early_strain + in;
    stretch_ = lateral + in;
    strain_ = strain + in;
    known_ = false;
    settle_decided();
    const Move& coming = human_next ? kMoves[0] : next_move;
    bot_swing_ = swing_length(coming, receiver_);

    swing_[h] = {};
    queued_ = {};
    last_event_ = {hitter, quality};
    ++events_;
    since_plane_ = 0.0f;
    since_net_ = 0.0f;
    net_touched_ = false;
    body_checked_ = false;
    bot_pressed_ = human_next || (fault_ && !scripted);
    intent_error_ = scripted ? (shots_ % 2 == 0 ? 0.25f : -0.25f) : (human_next ? 0.0f : next_move.difficulty * 0.02f);
}

// The swing ends where the ball is now: close to the plane it was aimed at is a hit, and how close decides how clean. A harder stroke
// has a narrower window.
void Rally::resolve_swing() {
    const Side side = receiver_;
    swing_[index_of(side)] = {};
    balance_[index_of(side)] = std::max(0.0f, balance_[index_of(side)] - 0.85f * std::clamp(strain_ / 0.7f, 0.0f, 1.0f));
    const float error = meeting_.time > 1e-4f ? -meeting_.time : since_plane_;
    const float size = std::fabs(error);
    const float window = 1.0f - kHardNarrowing * plan(side).difficulty;
    const Contact timing = size <= kPerfectTiming * window ? Contact::Perfect : size <= 0.10f * window ? Contact::Good : size <= 0.20f ? Contact::Poor : Contact::Whiff;
    const Contact reach = stretch_ >= 0.38f ? Contact::Whiff : stretch_ >= 0.24f ? Contact::Poor : stretch_ >= 0.12f ? Contact::Good : Contact::Perfect;
    const Contact quality = std::max(timing, reach);
    if (fault_ || quality == Contact::Whiff) {
        last_event_ = {side, Contact::Whiff};
        ++events_;
        return;
    }
    strike(quality);
}

void Rally::remote_swing(Side side, const SwingReport& report) {
    if (control_[index_of(side)] != Control::Remote) return;
    plan_[index_of(side)] = std::min<std::size_t>(report.move, kMoveCount - 1);
    charge_used_[index_of(side)] = report.charge;
    begin_swing(side, report.duration);
}

void Rally::remote_hit(Side hitter, const HitReport& report, float lag) {
    const std::size_t h = index_of(hitter);
    if (control_[h] != Control::Remote) return;
    const std::size_t move = std::min<std::size_t>(report.move, kMoveCount - 1);
    plan_[h] = move;
    charge_used_[h] = report.charge;
    const Vec3 landing{report.landing_x, court_.surface_height + kBallRadius, report.landing_z};
    ball_ = {report.origin, aim_velocity(report.origin, report.spin, landing, std::max(report.flight, 0.2f)), report.spin};
    if (report.sink) ball_.velocity.y *= 0.45f;
    incoming_dead_ = kMoves[move].dead && report.quality != Contact::Poor;
    land(hitter, report.quality, 1.0f, 0.0f, kMoves[move].spin, std::max(lag, 0.0f));
}

void Rally::remote_point(bool defender_won) {
    if (phase_ != Phase::Live || control_[index_of(receiver_)] != Control::Remote) return;
    fault_ = defender_won;
    finish_point();
}

void Rally::predict() {
    if (phase_ == Phase::Serving) {
        meeting_ = {ball_.position, countdown_};
        return;
    }
    if (phase_ == Phase::Resting) {
        meeting_ = {ball_.position, 0.0f};
        return;
    }

    const float toward = side_sign(receiver_);
    Ball ghost = ball_;
    float elapsed = 0.0f;
    while (elapsed < 3.0f && ghost.position.z * toward < meet_depth_) {
        step_ball(ghost, kStep);
        elapsed += kStep;
    }
    meeting_ = {ghost.position, elapsed};
}

void Rally::update(float dt) {
    clock_ += dt;
    bounce_count_ = 0;
    for (std::size_t i = 0; i < 2; ++i) {
        since_jump_[i] += dt;
        hop_tendency_[i] = std::max(0.0f, hop_tendency_[i] - 0.08f * dt);
        slow_[i] = std::max(0.0f, slow_[i] - 1.2f * dt);
    }
    for (std::size_t i = 0; i < 2; ++i) {
        const float steadied = phase_ == Phase::Resting ? 2.0f : restless_[i] ? 1.8f : 1.0f;
        balance_[i] = std::min(1.0f, balance_[i] + kBalanceRecovery * dt * steadied);
    }
    since_hit_ += dt;

    if (phase_ == Phase::Serving) {
        countdown_ -= dt;
        Swing& swing = swing_[index_of(server_)];
        if (control_[index_of(server_)] == Control::Remote) {
            if (swing.active) swing.age = std::min(swing.age + dt, swing.duration);
            predict();
            return;
        }
        if (!swing.active && countdown_ <= kSwingTime) begin_swing(server_);
        if (swing.active) swing.age += dt;
        if (countdown_ <= 0.0f || swing.age >= swing.duration) strike(Contact::Perfect);
        predict();
        return;
    }

    const auto note = [this](Touch touch, float speed) {
        if (bounce_count_ < bounces_.size()) bounces_[bounce_count_++] = {touch, ball_.position.x, ball_.position.z, speed};
    };
    for (float left = dt; left > 0.0f; left -= kStep) {
        const float falling = ball_.velocity.y;
        const float speed = ball_.velocity.length();
        if (step_ball(ball_, std::min(kStep, left)) && !net_touched_) {
            net_touched_ = true;
            since_net_ = 0.0f;
            note(Touch::Net, speed);
        }
        if (falling < -0.4f && ball_.velocity.y >= 0.0f) note(ball_.position.y > court_.surface_height ? Touch::Table : Touch::Floor, speed);
    }

    if (phase_ == Phase::Live) {
        const Side side = receiver_;
        const float depth = ball_.position.z * side_sign(side);
        since_plane_ = depth >= meet_depth_ ? since_plane_ + dt : 0.0f;
        if (net_touched_) since_net_ += dt;

        Swing& swing = swing_[index_of(side)];
        if (control_[index_of(side)] == Control::Remote) {
            if (swing.active) swing.age = std::min(swing.age + dt, swing.duration);
            const bool passed = depth > meet_depth_ + 0.9f || since_hit_ > 6.0f || (net_touched_ && since_net_ > 0.8f);
            remote_wait_ = passed ? remote_wait_ + dt : 0.0f;
            if (remote_wait_ > kRemoteGrace) finish_point();
            predict();
            return;
        }
        if (queued_[index_of(side)] && meeting_.time + queued_late_[index_of(side)] <= queued_duration_[index_of(side)]) {
            queued_[index_of(side)] = false;
            begin_swing(side, queued_duration_[index_of(side)]);
        }
        settle_decided();
        const std::size_t own = index_of(side);
        if (charging_[own] && !queued_[own] && !swing.active) {
            const Chord chord = charge_chord_[own];
            const Move& move = kMoves[move_for(chord)];
            if (meeting_.time + clumsiness(side, move) <= kSwingTime * move.swing) commit(side, chord, charge_[own]);
        }
        if (!bot_pressed_ && !swing.active && meeting_.time <= bot_swing_ - intent_error_) {
            bot_pressed_ = true;
            begin_swing(side, bot_swing_);
        }
        if (swing.active) {
            swing.age += dt;
            if (swing.age >= swing.duration) resolve_swing();
        }
        if (phase_ != Phase::Live || receiver_ != side) {
            predict();
            return;
        }

        if (!body_checked_ && !fault_ && !swing.active && !queued_[own] && depth > meet_depth_ + 0.28f) {
            body_checked_ = true;
            if (random() < 0.45f) {
                body_hit();
                predict();
                return;
            }
        }
        if (depth > meet_depth_ + 0.9f || since_hit_ > 6.0f || (net_touched_ && since_net_ > 0.8f)) finish_point();
    } else {
        for (Swing& swing : swing_) {
            if (!swing.active) continue;
            swing.age += dt;
            if (swing.age >= swing.duration) swing = {};
        }
        countdown_ -= dt;
        if (countdown_ <= 0.0f && !halted_) serve_ready();
    }
    predict();
}

}
