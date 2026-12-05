#include "app/app.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "app/screens.hpp"
#include "assets/files.hpp"

namespace pingping::app {

namespace {

void nothing(App&) {}

struct ScreenSpec {
    Enter enter;
    Run run;
};

// Indexed by Screen.
constexpr std::array<ScreenSpec, kScreenCount> kScreens{{
    {enter_title, run_title},
    {nothing, run_local_match},
    {enter_customize, run_customize},
    {enter_combos, run_combos},
    {enter_credits, run_credits},
    {nothing, run_match},
    {enter_pause, run_pause},
    {nothing, run_finished},
}};

constexpr std::array<std::string_view, 7> kDebugScreens{"title", "localmatch", "customize", "combos", "credits", "pause", "finished"};

constexpr float kStep = 1.0f / 60.0f;
constexpr int kMaxFastForward = 60 * 900;
// The camera of the backdrop starts as the broadcast one and then drifts: yaw swings about 0.5 rad each way, once every 31 s.
constexpr float kSwayRate = 0.2f;
constexpr float kSwayDrive = 0.07f;
constexpr float kSwayDelay = 1.6f;

std::size_t index_of(Screen screen) { return static_cast<std::size_t>(screen); }

void enter(App& app, Page page) {
    app.focus = ui::Focus{};
    app.focus.set(page.focus);
    app.age = 0.0f;
    app.navigator.hold_until_released();
    kScreens[index_of(page.screen)].enter(app);
}

// The match runs under whatever the stack says; only a match hands the pads to the game, and without START (that is the pause button).
game::Input match_input(const Controls& controls) {
    game::Input input = controls.input;
    for (game::PadState& pad : input.pads) pad.start = false;
    return input;
}

game::Input backdrop_input(App& app) {
    game::Input input;
    if (app.game.camera() == game::CameraStyle::Broadcast && app.age > kSwayDelay) app.game.set_camera(game::CameraStyle::Free);
    input.orbit = kSwayDrive * std::cos(kSwayRate * app.clock);
    return input;
}

game::Input game_input(App& app, const Controls& controls) {
    const Screen screen = top(app).screen;
    if (screen == Screen::Match) return match_input(controls);
    if (app.backdrop) return backdrop_input(app);
    game::Input input;
    if (screen == Screen::Customize) {
        input.orbit = controls.input.orbit;
        input.tilt = controls.input.tilt;
        input.zoom = controls.input.zoom;
    }
    return input;
}

// Plays the quiet match ahead without drawing, so a screen that needs a certain moment (a finished match) can open on it.
void fast_forward(App& app, int steps, bool until_finished) {
    for (int i = 0; i < steps && !(until_finished && app.game.finished()); ++i) app.game.update({}, kStep);
}

void open(App& app, std::string_view name) {
    const auto known = std::find(kDebugScreens.begin(), kDebugScreens.end(), name);
    const std::size_t which = static_cast<std::size_t>(known - kDebugScreens.begin());
    go(app, Screen::Title);
    switch (which) {
        case 1: push(app, Screen::LocalMatch); break;
        case 2: push(app, Screen::Customize); break;
        case 3: push(app, Screen::Combos); break;
        case 4: push(app, Screen::Credits); break;
        case 5:
            start_match(app, game::Lineup::cpu_vs_cpu());
            fast_forward(app, 60 * 5, false);
            push(app, Screen::Pause);
            break;
        case 6: {
            const unsigned best_of = std::exchange(app.session.best_of, 1u);
            start_match(app, game::Lineup::cpu_vs_cpu());
            app.session.best_of = best_of;
            fast_forward(app, kMaxFastForward, true);
            go(app, Screen::Finished);
            break;
        }
        default: break;
    }
}

}

App::App(game::Game& game, Options options_) : game{game}, options{std::move(options_)} {
    go(*this, Screen::Title);
    open(*this, options.debug);
}

const Page& top(const App& app) { return app.stack[app.depth - 1]; }

void go(App& app, Screen screen) {
    app.depth = 1;
    app.stack[0] = {screen, 0};
    enter(app, app.stack[0]);
}

void push(App& app, Screen screen) {
    if (app.depth >= app.stack.size()) return;
    app.stack[app.depth - 1].focus = app.focus.current();
    app.stack[app.depth++] = {screen, 0};
    enter(app, top(app));
}

void pop(App& app) {
    if (app.depth <= 1) return;
    --app.depth;
    enter(app, top(app));
}

void show_backdrop(App& app) {
    app.game.fitting_room(std::nullopt);
    app.game.restart(game::Lineup::cpu_vs_cpu(), app.session.best_of, app.frames + 1);
    app.game.set_camera(game::CameraStyle::Broadcast);
    app.backdrop = true;
}

void start_match(App& app, game::Lineup lineup) {
    app.session.lineup = lineup;
    app.game.fitting_room(std::nullopt);
    app.game.restart(lineup, app.session.best_of, app.frames + 1);
    app.game.set_camera(app.session.camera);
    app.backdrop = false;
    app.match = {};
    go(app, Screen::Match);
}

void frame(App& app, const Controls& controls, float dt, ui::DrawList& list) {
    app.dt = dt;
    ++app.frames;
    app.age += dt;
    app.clock += dt;
    app.start_pressed = controls.start && !app.start_held;
    app.start_held = controls.start;
    const ui::NavInput presses = app.navigator.update(controls.nav, dt);

    if (app.backdrop && app.game.finished()) show_backdrop(app);
    app.game.update(game_input(app, controls), dt);

    const Screen screen = top(app).screen;
    list.set_opacity(screen == Screen::Match ? 1.0f : ui::smooth(app.age / list.theme().fade_time));
    kScreens[index_of(screen)].run(app, presses, list);
    list.set_opacity(1.0f);
}

std::span<const std::string_view> debug_screens() { return kDebugScreens; }

}
