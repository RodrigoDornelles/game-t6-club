#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "t6club/game/court.hpp"
#include "t6club/game/moves.hpp"
#include "t6club/game/shot.hpp"
#include "t6club/game/side.hpp"
#include "t6club/base/math.hpp"

namespace T6::game {

inline constexpr float kBallRadius = 0.02f;
using base::kGravity;

struct Ball {
    base::Vec3 position;
    base::Vec3 velocity;
    base::Vec3 spin;
};

// Where and when the ball will next be within reach of the player about to return it.
struct Meeting {
    base::Vec3 point;
    float time = 0.0f;
};

enum class Phase : std::uint8_t { Serving, Live, Resting };

// Who decides when a player swings: a person pressing a button, the rally itself with a bit of human error, or a person on another
// machine, whose strokes arrive as reports (see HitReport) and who is never judged here: the machine of whoever defends owns the ball.
enum class Control : std::uint8_t { Bot, Human, Remote };

// How a swing met the ball. Perfect and Good play the intended shot (Good with some error), Poor is a mishit (floaty, long or into the
// net), Body is the ball hitting the player, Whiff is a swing at nothing.
enum class Contact : std::uint8_t { None, Perfect, Good, Poor, Body, Whiff };

// From the press to the contact; the forward stroke is already drawn back when it starts, so this is the explosive part.
inline constexpr float kSwingTime = 0.32f;
// A stroke committed late is swung faster, but never in less than this share of its time.
inline constexpr float kQuickest = 0.55f;
// A contact this close to the ideal moment is Perfect, narrowed by a fraction of the stroke's difficulty.
inline constexpr float kPerfectTiming = 0.04f;
inline constexpr float kHardNarrowing = 0.25f;

// How far from the meeting point the ball may still be when `move` is committed and be swung to a Perfect contact: any later and even the
// quickest swing ends behind the ball by more than the window.
constexpr float latest_commit(const Move& move) { return kQuickest * kSwingTime * move.swing - kPerfectTiming * (1.0f - kHardNarrowing * move.difficulty); }

struct Swing {
    bool active = false;
    float age = 0.0f;
    float duration = kSwingTime;
};

struct Event {
    Side side = Side::Home;
    Contact contact = Contact::None;
};

// What the other end of a match over the network needs to play a stroke made here, in the frame of whoever made it (who is Home).
// A swing is reported when it starts so the paddle moves on both screens; a point by whoever defended, since it is their ball. The hit is
// the trajectory as a few waypoints, not as a state to simulate: where the ball was struck, where it will bounce on the other half and
// how long it takes, plus the spin. Whoever receives it solves the parabola for itself (aim_velocity, the same solver), so the bounce
// lands on the same spot whatever the machine, and the next stroke starts a new trajectory from wherever the ball is then.
struct SwingReport {
    std::uint8_t move = 0;
    float duration = kSwingTime;
    float charge = 0.0f;
};

struct HitReport {
    std::uint8_t move = 0;
    Contact quality = Contact::Perfect;
    float charge = 0.0f;
    base::Vec3 origin;
    float landing_x = 0.0f;
    float landing_z = 0.0f;
    float flight = 1.0f;
    base::Vec3 spin;
    bool sink = false;
};

// Where the ball touched something this update, for whoever makes the sounds: x is across the table, speed the one it arrived with.
enum class Touch : std::uint8_t { Table, Floor, Net };
struct Bounce {
    Touch touch = Touch::Table;
    float x = 0.0f;
    float z = 0.0f;
    float speed = 0.0f;
};
inline constexpr std::size_t kMaxBounces = 6;

// A scripted match: shots with chosen spin and direction are launched so that, spin and drag included, they land on
// a chosen spot; points end after a set number of shots with one nobody returns, then both players catch their breath.
// It stands in for the real physics, which belongs to whoever just defended.
class Rally {
public:
    explicit Rally(const Court& court);

    void update(float dt);

    // Handing a player over mid-ball is safe: a bot stops pressing on its own, and a bot taking over picks its stroke and times it.
    void set_control(Side side, Control control);
    // A human who presses before the ball is near enough loses the stroke instead of having it queued.
    void set_strict(bool strict) { strict_ = strict; }
    bool strict() const { return strict_; }
    Control control(Side side) const { return control_[index_of(side)]; }
    // A person's stroke, as read by the controller. A stroke finished before the ball is close enough waits and starts when the
    // swing will end where the ball is, a late one is swung a little faster; either way the player's own clumsiness (a harder stroke,
    // an off-balance body) leaves the contact a bit behind the ball. Refused while there is no ball to play or a swing is on its way.
    bool commit(Side side, Chord chord, float charge);
    // The button pressed while the ball is far: a small hop that makes the player more agile when the ball arrives.
    void jump(Side side);
    // The button held while the ball comes: the stroke is wound up (level 0..1) and goes off by itself as the ball arrives, with
    // whatever level it has by then. A player who holds on for too long gets restless and hops on the spot, which steadies the body.
    void set_charge(Side side, bool charging, float level, Chord chord = hold(), bool restless = false);
    // How heavy the stroke being prepared is, 0..1, known as soon as the player has chosen it: a hold knows its strength from the
    // charge it has, a queued or swinging stroke from the move being played. The body winds up for it before the ball is there.
    float heft(Side side) const;
    // True once the stroke about to be played is known: always for a bot, for a person when it is chosen, queued, swinging or held.
    bool decided(Side side) const { const std::size_t i = index_of(side); return control_[i] == Control::Bot || queued_[i] || charging_[i] || swing_[i].active; }
    // What the legs can really do right now, so a body that is drawn running never does more than the rules allow: the ceilings on the
    // sideways and forward speed (m/s) and how long after the ball is hit before the legs react (s).
    float run_speed(Side side) const;
    float advance_speed(Side side) const;
    float reaction(Side side) const;
    bool restless(Side side) const { return restless_[index_of(side)]; }
    // Which way the player wants to stand, -1..1: x from left to right, z from back to close to the table.
    void set_tendency(Side side, float x, float z);
    Window window(Side side) const;
    const Move& plan(Side side) const { return kMoves[plan_[index_of(side)]]; }
    std::size_t last_move(Side side) const { return last_move_[index_of(side)]; }
    unsigned moves() const { return moves_; }
    Side last_mover() const { return last_mover_; }
    float fairplay(Side side) const { return fairplay_[index_of(side)]; }
    // How dirty the player has played, or how much they have been played dirty against and will now answer in kind: whichever is higher.
    float antigame(Side side) const { return std::max(antigame_[index_of(side)], grudge_[index_of(side)]); }
    float hop_tendency(Side side) const { return hop_tendency_[index_of(side)]; }
    unsigned jumps(Side side) const { return jumps_[index_of(side)]; }
    float lean_x(Side side) const { return tendency_[index_of(side)].x; }
    float lean_z(Side side) const { return tendency_[index_of(side)].z; }
    // Where the player's body drifts to when nothing asks it elsewhere, in world meters across the table.
    float center_x(Side side) const;
    const Swing& swing(Side side) const { return swing_[index_of(side)]; }
    unsigned events() const { return events_; }
    float aggression(Side side) const { return pinned_[index_of(side)] ? aggression_[index_of(side)] : std::clamp(aggression_[index_of(side)] + reaction_[index_of(side)], 0.0f, 1.0f); }
    // Fixes a player's aggression at `value` (0..1): no more drifting and no reacting to the opponent.
    void set_aggression(Side side, float value);
    bool pinned(Side side) const { return pinned_[index_of(side)]; }
    // How far past comfortable arm's reach the incoming ball is by the time the receiver can get there (metres); the paddle stops that much short.
    float stretch() const { return stretch_; }
    // 1 when the player is centred over their feet, lower after a long lunge until they recover; an unbalanced player is slow to react and to run.
    float balance(Side side) const { return balance_[index_of(side)]; }
    const Event& last_event() const { return last_event_; }
    // What the ball touched during the last update(), in order.
    std::span<const Bounce> bounces() const { return {bounces_.data(), bounce_count_}; }

    const Ball& ball() const { return ball_; }
    Phase phase() const { return phase_; }
    Side receiver() const { return receiver_; }
    const Meeting& meeting() const { return meeting_; }
    const Shot& planned() const { return planned_; }
    bool receiver_misses() const { return misses_; }
    unsigned shots() const { return shots_; }

    // Points finished so far and who won the last one: whoever hit the last ball that stayed in play loses it by missing it, or the
    // hitter of a ball that was never going to land on the table loses it by faulting.
    unsigned points() const { return points_; }
    Side point_winner() const { return point_winner_; }
    // Who serves the next point; the rally never chooses, the score does.
    void set_server(Side side) { server_ = side; }
    Side server() const { return server_; }
    // While halted a finished point is not followed by a serve (the match is over).
    void halt(bool halted) { halted_ = halted; }
    // Both players stand easy where they are and no serve follows (a fitting room).
    // A different run of luck and a new draw of the players' temperaments; without it every match from a fresh start plays out the same.
    void reseed(unsigned seed);
    void relax() {
        phase_ = Phase::Resting;
        halted_ = true;
    }
    void restart(Side server);

    // A match over the network: with reporting on, the strokes of a Human side and the points it ends are put aside for take_*() to hand
    // to the other machine, and a Remote side's come back through remote_*().
    void set_reporting(bool on) { reporting_ = on; }
    std::optional<SwingReport> take_swing() { return std::exchange(swing_report_, std::nullopt); }
    std::optional<HitReport> take_hit() { return std::exchange(hit_report_, std::nullopt); }
    // True when the side that defended (the reporter) won the point.
    std::optional<bool> take_point() { return std::exchange(point_report_, std::nullopt); }
    void remote_swing(Side side, const SwingReport& report);
    // The ball arrives as the hitter left it and is flown on for `lag` seconds, the time it spent on the way.
    void remote_hit(Side hitter, const HitReport& report, float lag);
    void remote_point(bool defender_won);

private:
    struct Target {
        float x;
        float depth;
    };

    float default_depth() const;
    void serve_ready();
    base::Vec3 aim_velocity(base::Vec3 from, base::Vec3 spin, base::Vec3 landing, float flight) const;
    float choose_meeting_depth(Ball ball) const;
    void fly(Ball& ball, float dt) const;
    bool collide(Ball& ball) const;
    void predict();
    void strike(Contact quality);
    void land(Side hitter, Contact quality, float clean, float antigame_extra, Spin played, float lag);
    void resolve_swing();
    void begin_swing(Side side, float duration = kSwingTime);
    float reaction_time(Side side, bool decided) const;
    float swing_length(const Move& move, Side side) const;
    float clumsiness(Side side, const Move& move) const;
    void drift_moods();
    bool step_ball(Ball& ball, float dt) const;
    bool lands_on_table(Ball ball, Side target) const;
    float reach_stretch(Side receiver, float target_x, float time, float& strain, bool decided) const;
    float depth_stretch(Side receiver, float meet_depth, float time, bool decided) const;
    void settle_decided();
    float expected_x(Side side, float ahead) const;
    float agility(Side side) const;
    std::size_t choose_move(Side side);
    Target hardest_target(Side receiver, float flight) const;
    void apply_move(Side hitter, const Move& move, float clean);
    float random();
    void roll_characters();
    void body_hit();
    void finish_point();

    Court court_;
    Ball ball_;
    Phase phase_ = Phase::Serving;
    Side receiver_ = Side::Home;
    Side server_ = Side::Home;
    Shot planned_;
    float since_hit_ = 0.0f;
    float countdown_ = 0.0f;
    float meet_depth_ = 2.3f;
    bool misses_ = false;
    unsigned shots_ = 0;
    unsigned plays_ = 0;
    unsigned points_ = 0;
    Side point_winner_ = Side::Home;
    bool halted_ = false;
    unsigned shots_in_point_ = 0;
    unsigned point_length_ = 0;
    Meeting meeting_;

    std::array<Control, 2> control_{Control::Bot, Control::Bot};
    std::array<Swing, 2> swing_{};
    Event last_event_;
    std::array<Bounce, kMaxBounces> bounces_{};
    std::size_t bounce_count_ = 0;
    unsigned events_ = 0;
    float intent_error_ = 0.0f;
    float clock_ = 0.0f;
    float stretch_ = 0.0f;
    float strain_ = 0.0f;
    std::array<float, 2> balance_{1.0f, 1.0f};
    struct Lean {
        float x = 0.0f;
        float z = 0.0f;
    };
    std::array<std::size_t, 2> plan_{};
    std::array<std::size_t, 2> last_move_{};
    unsigned moves_ = 0;
    Side last_mover_ = Side::Home;
    std::array<float, 2> fairplay_{0.5f, 0.5f};
    std::array<float, 2> antigame_{};
    std::array<float, 2> grudge_{};
    std::array<float, 2> honesty_{0.6f, 0.6f};
    std::array<float, 2> charge_{};
    std::array<float, 2> charge_used_{};
    std::array<bool, 2> charging_{};
    std::array<bool, 2> queued_{};
    bool strict_ = false;
    bool reporting_ = false;
    std::optional<SwingReport> swing_report_;
    std::optional<HitReport> hit_report_;
    std::optional<bool> point_report_;
    float remote_wait_ = 0.0f;
    float early_stretch_ = 0.0f;
    float early_strain_ = 0.0f;
    bool known_ = false;
    std::array<bool, 2> restless_{};
    std::array<Chord, 2> charge_chord_{};
    std::array<float, 2> queued_duration_{};
    std::array<float, 2> queued_late_{};
    std::array<float, 2> hop_tendency_{};
    std::array<float, 2> since_jump_{1.0f, 1.0f};
    std::array<unsigned, 2> jumps_{};
    std::array<float, 2> slow_{};
    std::array<Lean, 2> tendency_{};
    std::array<int, 2> dead_streak_{};
    bool incoming_dead_ = false;
    std::array<float, 2> stand_x_{};
    std::array<float, 2> hit_time_{-10.0f, -10.0f};
    float since_plane_ = 0.0f;
    float since_net_ = 0.0f;
    bool net_touched_ = false;
    bool fault_ = false;
    bool body_checked_ = false;
    bool bot_pressed_ = false;
    float bot_swing_ = kSwingTime;
    std::array<float, 2> reaction_{};
    std::array<bool, 2> pinned_{};
    std::array<float, 2> personality_{0.35f, 0.65f};
    std::array<float, 2> aggression_{0.35f, 0.65f};
    static constexpr unsigned kDefaultSeed = 0x2545F491u;
    unsigned seed_ = kDefaultSeed;
};

}
