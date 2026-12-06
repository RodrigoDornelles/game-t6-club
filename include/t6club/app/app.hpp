#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "t6club/app/combos.hpp"
#include "t6club/app/credits.hpp"
#include "t6club/app/net.hpp"
#include "t6club/i18n/languages.hpp"
#include "t6club/game/camera_style.hpp"
#include "t6club/game/game.hpp"
#include "t6club/game/input.hpp"
#include "t6club/game/lineup.hpp"
#include "t6club/settings/settings.hpp"
#include "t6club/ui/draw_list.hpp"
#include "t6club/ui/navigator.hpp"

namespace T6::app {

enum class Screen : std::uint8_t { Title, LocalMatch, Customize, Combos, Options, Language, Setup, Credits, Match, Pause, Finished, Multiplayer, Create, Browse, Room };
inline constexpr std::size_t kScreenCount = 15;

// One frame of everything the frontend is holding. `nav` is for the menus (its pointer included), `input` for the match and the camera;
// `start` is on both because START opens the pause menu in a match and confirms in a menu.
struct Controls {
    ui::Nav nav;
    bool start = false;
    game::Input input;
};

struct Options {
    // Where assets/ lives: Credits.txt is read from here.
    std::string directory;
    // The screen to open on (see debug_screens in app.cpp); empty opens the title.
    std::string debug;
    // Whether "1P vs 2P" and "Multiplayer" can be chosen in Local Match; off, their cards stay there greyed.
    bool player2 = true;
    bool multiplayer = true;
    // No settings were saved yet: the game opens by asking the language.
    bool first_run = false;
    // What the frontend offers for a match over the network.
    Link link = Link::None;
};

// What was chosen so far; it outlives every match of the session.
struct Session {
    game::Lineup lineup = game::Lineup::one_vs_cpu();
    game::CameraStyle camera = game::CameraStyle::Broadcast;
    settings::Settings settings;
};

// A screen on the stack: Back returns to the one below with the focus where it was.
struct Page {
    Screen screen = Screen::Title;
    int focus = 0;
};

struct CustomizeState {
    int player = 0;
    float shown_player = 0.0f;
    // Body (the shape) or Outfit (the skirt now, the clothes one day).
    int section = 0;
    float shown_section = 0.0f;
    std::array<bool, 2> feminine{};
    std::array<float, 2> shown_feminine{};
    std::array<float, 2> shown_skirt{};
    std::array<char, 8> number_label{};
    // The Rotate row has focus, so the held arrows turn the camera around the character; `spin` eases that turn in and out.
    bool rotating = false;
    float spin = 0.0f;
    // -1 or 1 while a pointer holds the left or right turn button of the Rotate row.
    int pointer_spin = 0;
};

struct OptionsState {
    int tab = 0;
    float shown_tab = 0.0f;
};

// Looking around: the menu fades out and the arrows, the right stick, L1 / R1 and a pointer drag steer the camera until OK, Back or a tap.
struct LookState {
    bool on = false;
    float shown = 0.0f;
    // The pause menu turns the match camera loose for it and puts the chosen style back afterwards.
    bool restore_camera = false;
};

// A short message over a menu, such as the answer to a card that cannot be chosen yet.
struct Notice {
    std::string_view text;
    float age = 1000.0f;
};

struct ComboState {
    int tab = 0;
    float shown_tab = 0.0f;
};

struct CreditsState {
    float scroll = 0.0f;
    float shown_scroll = 0.0f;
    bool measured = false;
    std::vector<float> heights;
    float total = 0.0f;
};

// A stroke name rising from where the ball was hit; `age` counts up and the label is gone at kStrokeLabelLife.
struct StrokeLabel {
    std::string text;
    base::Vec3 origin;
    float age = 1000.0f;
};

// A sound the interface asks for; the core turns it into audio.
enum class Cue : std::uint8_t { Move, Confirm, Back, PointScored, GamePoint, MatchPoint };

struct MatchState {
    std::array<StrokeLabel, 4> labels;
    std::size_t next_label = 0;
    unsigned seen_moves = 0;
    // Seconds since the match was won; the result screen comes after a beat so the last point can be seen.
    float won_for = 0.0f;
    // 0 nothing at stake, 1 game point, 2 match point; a toast shows when it rises.
    int stakes = 0;
    unsigned games_played = 0;
    unsigned seen_points = 0;
    std::array<char, 48> toast_text{};
    std::string_view toast;
    float toast_age = 1000.0f;
};

// The whole application as plain data; the screens are free functions in screens.hpp that read and change it.
//
// The core reads the menu's settings through settings() and applies them when settings_changed() reports an edit; the first values come
// from the constructor, so the ones it loaded show in Options.
struct App {
    App(game::Game& game, Options options, settings::Settings initial = {});
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    game::Game& game;
    Options options;
    Session session;

    ui::Navigator navigator;
    ui::Focus focus;
    std::array<Page, 4> stack{};
    std::size_t depth = 1;
    float age = 0.0f;
    float dt = 0.0f;
    // Counts frames; it is what new matches are seeded with.
    unsigned frames = 0;
    float clock = 0.0f;
    // Where a room is hosted through, an index of kRelayNames: Sao Paulo, as the other games of the frontend start.
    unsigned relay = 1;
    bool start_held = false;
    bool start_pressed = false;
    // True while the title's quiet match (and its slow camera) is what the scene shows.
    bool backdrop = false;
    bool settings_dirty = false;
    // A match over the network is on: the game advances only with the other side's pad (Net::step).
    bool versus = false;
    // Who plays on each side in a match over the network: this machine's player first.
    std::array<Name, 2> versus_names{};
    ui::PointerInput pointer;
    // A press that began outside the menu's panel: dragging it turns the camera (Customize and Pause).
    bool orbiting = false;
    LookState look;
    Notice notice;

    // What the Start screen picked, waiting on the match setup before it begins.
    game::Lineup setup_lineup = game::Lineup::one_vs_cpu();
    std::string_view setup_title;

    CustomizeState customize;
    OptionsState options_view;
    ComboState combo_tab;
    CreditsState credits_view;
    MatchState match;
    i18n::Languages languages;
    ComboBook book;
    Credits credits;
    std::array<char, 64> camera_label{};
    // Counts down from 1 after the pause menu changed the camera; the window stays faint meanwhile so the new view can be seen.
    float camera_glance = 0.0f;

    const settings::Settings& settings() const { return session.settings; }
    // True once after the player changed a setting; reading it clears it.
    bool settings_changed() { return std::exchange(settings_dirty, false); }

    // The network side of a match room, always there (it may offer nothing).
    std::unique_ptr<Net> net;

    std::array<Cue, 8> cue_queue{};
    std::size_t cue_count = 0;
    void play(Cue cue) {
        if (cue_count < cue_queue.size()) cue_queue[cue_count++] = cue;
    }
    // The sounds asked for since the last call, which the core plays.
    std::span<const Cue> take_cues() {
        const std::size_t count = std::exchange(cue_count, 0);
        return {cue_queue.data(), count};
    }
};

const Page& top(const App& app);

// Replaces the whole stack by `screen`, as a menu does when it starts something new.
void go(App& app, Screen screen);
// Opens `screen` over the current one; pop() comes back to it.
void push(App& app, Screen screen);
void pop(App& app);

// A fresh match with the session's best-of and camera, over whatever the stack was. A `seed` of zero draws a new one.
void start_match(App& app, game::Lineup lineup, unsigned seed = 0, game::Side first_server = game::Side::Home);
// A match over the network begins: this machine plays Home and the other person Away, each in their own frame (see game::Game), and the
// host serves first. The other person's name and look come from the room.
void start_versus(App& app);
// How a side is called on the score pill and in results: the names of the room in a match over the network.
std::string_view short_name(const App& app, game::Side side);
std::string_view full_name(const App& app, game::Side side);
// Leaves the network match, if there is one, and the room with it.
void leave_match(App& app);
// The title's quiet match: nobody can take over, the camera sways, nothing waits for input.
void show_backdrop(App& app);

// One frame: reads the controls, steps the game (the pads drive it only in a match), and builds the UI into `list`, which the caller has begun.
void frame(App& app, const Controls& controls, float dt, ui::DrawList& list);

// "title", "localmatch", ... the names t6club-debug accepts.
std::span<const std::string_view> debug_screens();

}
