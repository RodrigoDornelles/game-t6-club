#pragma once

#include <span>

#include "t6club/app/app.hpp"

namespace T6::app {

// Every screen is a pair of free functions: `enter` runs when it opens, `run` once per frame with the presses of that frame. A screen
// handles its input, changes the app or the game, and draws; the frame has already stepped the game.
using Enter = void (*)(App&);
using Run = void (*)(App&, const ui::NavInput&, ui::DrawList&);

void enter_title(App& app);
void run_title(App& app, const ui::NavInput& in, ui::DrawList& list);
void run_local_match(App& app, const ui::NavInput& in, ui::DrawList& list);
void enter_setup(App& app);
void run_setup(App& app, const ui::NavInput& in, ui::DrawList& list);
void enter_customize(App& app);
void run_customize(App& app, const ui::NavInput& in, ui::DrawList& list);
void enter_combos(App& app);
void run_combos(App& app, const ui::NavInput& in, ui::DrawList& list);
void run_options(App& app, const ui::NavInput& in, ui::DrawList& list);
void enter_language(App& app);
void run_language(App& app, const ui::NavInput& in, ui::DrawList& list);
void enter_credits(App& app);
void run_credits(App& app, const ui::NavInput& in, ui::DrawList& list);
void run_match(App& app, const ui::NavInput& in, ui::DrawList& list);
void enter_pause(App& app);
void run_pause(App& app, const ui::NavInput& in, ui::DrawList& list);
void run_finished(App& app, const ui::NavInput& in, ui::DrawList& list);
// A message over a menu, for an answer to something that cannot be done yet.
void show_notice(App& app, std::string_view text);
void draw_notice(const App& app, ui::DrawList& list);

void run_multiplayer(App& app, const ui::NavInput& in, ui::DrawList& list);
void enter_create(App& app);
void enter_browse(App& app);
void run_create(App& app, const ui::NavInput& in, ui::DrawList& list);
void run_browse(App& app, const ui::NavInput& in, ui::DrawList& list);
void enter_room(App& app);
void run_room(App& app, const ui::NavInput& in, ui::DrawList& list);

// Arrows, hover and clicks over `items` (spatial navigation along `move`, hit-testing for the pointer): returns the enabled item activated
// this frame, by OK on the focused one or a tap on it, or -1. Also eases the focus.
int navigate(App& app, std::span<const ui::Rect> items, ui::Dir move, const ui::NavInput& in, ui::ItemMask enabled = ui::kEveryItem);

// Fades the menu out and hands the camera to the player; OK, Back or a tap brings the menu back (app.cpp does both).
void look_around(App& app);

}
