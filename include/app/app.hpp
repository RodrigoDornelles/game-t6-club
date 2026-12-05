#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "app/combos.hpp"
#include "app/credits.hpp"
#include "game/camera_style.hpp"
#include "game/game.hpp"
#include "game/input.hpp"
#include "game/lineup.hpp"
#include "ui/draw_list.hpp"
#include "ui/navigator.hpp"

namespace pingping::app {

enum class Screen : std::uint8_t { Title, LocalMatch, Customize, Combos, Credits, Match, Pause, Finished };
inline constexpr std::size_t kScreenCount = 8;

// One frame of everything the frontend is holding. `nav` is for the menus, `input` for the match; `start` is on both because START
// opens the pause menu in a match and confirms in a menu.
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
    // Whether "1P vs 2P" is offered in Local Match.
    bool player2 = true;
};

// What was chosen so far; it outlives every match of the session.
struct Session {
    game::Lineup lineup = game::Lineup::one_vs_cpu();
    unsigned best_of = game::kDefaultBestOf;
    game::CameraStyle camera = game::CameraStyle::Broadcast;
};

// A screen on the stack: Back returns to the one below with the focus where it was.
struct Page {
    Screen screen = Screen::Title;
    int focus = 0;
};

struct CustomizeState {
    int player = 0;
    float shown_player = 0.0f;
    std::array<bool, 2> feminine{};
    std::array<float, 2> shown_feminine{};
    std::array<float, 2> shown_skirt{};
};

struct LocalState {
    float shown_best_of = 0.0f;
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

struct MatchState {
    // Seconds since the match was won; the result screen comes after a beat so the last point can be seen.
    float won_for = 0.0f;
    // 0 nothing at stake, 1 game point, 2 match point; a toast shows when it rises.
    int stakes = 0;
    unsigned games_played = 0;
    std::array<char, 48> toast_text{};
    std::string_view toast;
    float toast_age = 1000.0f;
};

// The whole application as plain data; the screens are free functions in screens.hpp that read and change it.
struct App {
    App(game::Game& game, Options options);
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
    bool start_held = false;
    bool start_pressed = false;
    // True while the title's quiet match (and its slow camera) is what the scene shows.
    bool backdrop = false;

    CustomizeState customize;
    LocalState local;
    ComboState combo_tab;
    CreditsState credits_view;
    MatchState match;
    ComboBook book;
    Credits credits;
    std::array<char, 40> camera_label{};
};

const Page& top(const App& app);

// Replaces the whole stack by `screen`, as a menu does when it starts something new.
void go(App& app, Screen screen);
// Opens `screen` over the current one; pop() comes back to it.
void push(App& app, Screen screen);
void pop(App& app);

// A fresh match with the session's best-of and camera, over whatever the stack was.
void start_match(App& app, game::Lineup lineup);
// The title's quiet match: nobody can take over, the camera sways, nothing waits for input.
void show_backdrop(App& app);

// One frame: reads the controls, steps the game (the pads drive it only in a match), and builds the UI into `list`, which the caller has begun.
void frame(App& app, const Controls& controls, float dt, ui::DrawList& list);

// "title", "localmatch", ... the names t6club-debug accepts.
std::span<const std::string_view> debug_screens();

}
