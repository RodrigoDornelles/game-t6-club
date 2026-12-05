#pragma once

#include "app/app.hpp"

namespace pingping::app {

// Every screen is a pair of free functions: `enter` runs when it opens, `run` once per frame with the presses of that frame. A screen
// handles its input, changes the app or the game, and draws; the frame has already stepped the game.
using Enter = void (*)(App&);
using Run = void (*)(App&, const ui::NavInput&, ui::DrawList&);

void enter_title(App& app);
void run_title(App& app, const ui::NavInput& in, ui::DrawList& list);
void run_local_match(App& app, const ui::NavInput& in, ui::DrawList& list);
void enter_customize(App& app);
void run_customize(App& app, const ui::NavInput& in, ui::DrawList& list);
void enter_combos(App& app);
void run_combos(App& app, const ui::NavInput& in, ui::DrawList& list);
void enter_credits(App& app);
void run_credits(App& app, const ui::NavInput& in, ui::DrawList& list);
void run_match(App& app, const ui::NavInput& in, ui::DrawList& list);
void enter_pause(App& app);
void run_pause(App& app, const ui::NavInput& in, ui::DrawList& list);
void run_finished(App& app, const ui::NavInput& in, ui::DrawList& list);

}
