#include "app/app.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "app/screens.hpp"
#include "app/demo_net.hpp"
#include "assets/files.hpp"

namespace T6::app {

namespace {

void nothing(App&) {}

struct ScreenSpec {
    Enter enter;
    Run run;
    // Whether SELECT (or the screen's own button) may hide it to look around the scene.
    bool looks;
};

// Indexed by Screen.
constexpr std::array<ScreenSpec, kScreenCount> kScreens{{
    {enter_title, run_title, false},
    {nothing, run_local_match, false},
    {enter_customize, run_customize, true},
    {enter_combos, run_combos, false},
    {nothing, run_options, false},
    {enter_language, run_language, false},
    {enter_setup, run_setup, false},
    {enter_credits, run_credits, false},
    {nothing, run_match, false},
    {enter_pause, run_pause, true},
    {nothing, run_finished, false},
    {nothing, run_multiplayer, false},
    {enter_browse, run_browse, false},
    {enter_room, run_room, false},
}};

constexpr std::array<std::string_view, 14> kDebugScreens{"title", "localmatch", "customize", "combos", "options", "language", "setup", "credits", "pause", "finished", "multiplayer", "browse", "room", "guest"};
constexpr std::array<Screen, 14> kDebugTargets{Screen::Title, Screen::LocalMatch, Screen::Customize, Screen::Combos, Screen::Options, Screen::Language, Screen::Setup, Screen::Credits, Screen::Pause, Screen::Finished, Screen::Multiplayer, Screen::Browse, Screen::Room, Screen::Room};

// The camera turns 1.6 rad/s at full stick (OrbitCamera keeps its rate private).
constexpr float kDragTurn = base::kPi;
constexpr float kCameraTurnRate = 1.6f;
constexpr float kSpinRate = 0.7f;
constexpr float kSpinEase = 0.3f;
constexpr std::array<ui::Hint, 4> kLookHints{{{"↑↓←→", "Orbit"}, {"Drag", "Orbit"}, {"L1 R1", "Zoom"}, {"A / B", "Done"}}};

constexpr float kStep = 1.0f / 60.0f;
constexpr int kMaxFastForward = 60 * 900;
// The camera of the backdrop starts as the broadcast one and then drifts: yaw swings about 0.5 rad each way, once every 31 s.
constexpr float kSwayRate = 0.2f;
constexpr float kSwayDrive = 0.07f;
constexpr float kSwayDelay = 1.6f;

std::size_t index_of(Screen screen) { return static_cast<std::size_t>(screen); }

void stop_looking(App& app) {
    app.game.centre_room(false);
    if (app.look.restore_camera) app.game.set_camera(app.session.camera);
    app.look.on = false;
    app.look.restore_camera = false;
}

void enter(App& app, Page page) {
    stop_looking(app);
    app.look.shown = 0.0f;
    app.orbiting = false;
    app.notice = {};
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

float axis(bool negative, bool positive) { return static_cast<float>(positive) - static_cast<float>(negative); }

// A drag turns the camera by as much as the pointer travelled: across the whole width is half a circle.
void add_drag(const App& app, ui::Vec2 screen, game::Input& input) {
    const ui::PointerInput& pointer = app.pointer;
    if (!pointer.down || !pointer.dragged || app.dt <= 0.0f) return;
    const float per_pixel = kDragTurn / screen.x / (kCameraTurnRate * app.dt);
    input.orbit -= pointer.delta.x * per_pixel;
    input.tilt += pointer.delta.y * per_pixel;
}

// The arrows and the shoulders steer too while looking around.
game::Input look_input(const App& app, const Controls& controls, ui::Vec2 screen) {
    game::Input input;
    input.orbit = controls.input.orbit + axis(controls.nav.left, controls.nav.right);
    input.tilt = controls.input.tilt + axis(controls.nav.down, controls.nav.up);
    input.zoom = controls.input.zoom + axis(controls.nav.previous, controls.nav.next);
    add_drag(app, screen, input);
    return input;
}

// The fitting room turns without any special mode: the held arrows on the Rotate row (eased), L2 / R2 and the right stick, which also
// tilts, and a drag that starts beside the panel.
game::Input customize_input(App& app, const Controls& controls, ui::Vec2 screen) {
    CustomizeState& state = app.customize;
    state.spin = ui::approach(state.spin, state.pointer_spin != 0 ? static_cast<float>(state.pointer_spin) : state.rotating ? axis(controls.nav.left, controls.nav.right) : 0.0f, app.dt, kSpinEase);
    game::Input input;
    input.orbit = controls.input.orbit + controls.input.zoom + kSpinRate * ui::smooth(std::abs(state.spin)) * (state.spin < 0.0f ? -1.0f : 1.0f);
    input.tilt = controls.input.tilt;
    if (app.orbiting) add_drag(app, screen, input);
    return input;
}

game::Input game_input(App& app, const Controls& controls, ui::Vec2 screen) {
    const Screen screen_now = top(app).screen;
    if (screen_now == Screen::Match) return match_input(controls);
    if (app.backdrop) return backdrop_input(app);
    if (app.look.on) return look_input(app, controls, screen);
    if (screen_now == Screen::Customize) return customize_input(app, controls, screen);
    game::Input input;
    if (app.orbiting) add_drag(app, screen, input);
    return input;
}

// SELECT opens the look; OK, Back, SELECT, START or a tap closes it. Returns true when this frame's presses were spent on it.
bool steer_look(App& app, const ui::NavInput& in) {
    if (!kScreens[index_of(top(app).screen)].looks) return false;
    if (!app.look.on) {
        if (!in.look) return false;
        look_around(app);
        return true;
    }
    if (in.ok || in.back || in.look || in.pointer.tapped() || app.start_pressed) {
        stop_looking(app);
        app.start_pressed = false;
    }
    return true;
}

void draw_look_hints(const App& app, ui::DrawList& list) {
    const float shown = ui::smooth(app.look.shown);
    if (shown <= 0.001f) return;
    list.set_opacity(shown);
    const float width = ui::measure(list, kLookHints);
    const ui::Rect safe = list.safe_area();
    const float left = safe.center().x - width * 0.5f;
    const float y = safe.bottom() - 20.0f;
    list.rect({left - 18.0f, y - 23.0f, width + 36.0f, 46.0f}, list.theme().hud, 23.0f);
    ui::draw(list, kLookHints, {left, y});
    list.set_opacity(1.0f);
}

// Plays the quiet match ahead without drawing, so a screen that needs a certain moment (a finished match) can open on it.
void fast_forward(App& app, int steps, bool until_finished) {
    for (int i = 0; i < steps && !(until_finished && app.game.finished()); ++i) app.game.update({}, kStep);
}

void open(App& app, std::string_view name) {
    const auto known = std::find(kDebugScreens.begin(), kDebugScreens.end(), name);
    const Screen which = known == kDebugScreens.end() ? Screen::Title : kDebugTargets[static_cast<std::size_t>(known - kDebugScreens.begin())];
    go(app, Screen::Title);
    switch (which) {
        case Screen::Title: break;
        case Screen::Pause:
            start_match(app, game::Lineup::cpu_vs_cpu());
            fast_forward(app, 60 * 5, false);
            push(app, Screen::Pause);
            break;
        case Screen::Finished: {
            start_match(app, game::Lineup::cpu_vs_cpu());
            app.game.restart(game::Lineup::cpu_vs_cpu(), 1u, app.frames + 1);
            fast_forward(app, kMaxFastForward, true);
            go(app, Screen::Finished);
            break;
        }
        case Screen::Room:
            if (name == "guest") {
                app.net->refresh();
                app.net->join(0);
            } else {
                app.net->host({app.session.settings.match_style, app.session.settings.best_of});
            }
            push(app, which);
            break;
        default: push(app, which); break;
    }
}

}

App::App(game::Game& game, Options options_, settings::Settings initial) : game{game}, options{std::move(options_)} {
    session.settings = initial;
    const bool rooms_demo = options.debug == "multiplayer" || options.debug == "browse" || options.debug == "room" || options.debug == "guest";
    net = std::make_unique<DemoNet>(rooms_demo ? Link::Rooms : options.link, rooms_demo);
    languages.load(options.directory);
    if (!languages.select(session.settings.language)) session.settings.language = std::string{i18n::kDefaultLanguage};
    book.build();
    go(*this, Screen::Title);
    open(*this, options.debug);
    if (options.first_run && options.debug.empty()) go(*this, Screen::Language);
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
    app.game.set_strict(false);
    app.game.restart(game::Lineup::cpu_vs_cpu(), app.settings().games(), app.frames + 1);
    app.game.set_camera(game::CameraStyle::Broadcast);
    app.backdrop = true;
}

void start_match(App& app, game::Lineup lineup) {
    app.session.lineup = lineup;
    app.game.fitting_room(std::nullopt);
    app.game.set_strict(app.settings().match_style == settings::MatchStyle::Hardcore);
    app.game.restart(lineup, app.settings().games(), app.frames + 1);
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
    const ui::Vec2 screen_size = list.screen().size();
    const ui::NavInput presses = app.navigator.update(controls.nav, dt, screen_size);
    app.pointer = presses.pointer;
    if (presses.back && top(app).screen != Screen::Match) app.play(Cue::Back);
    if (!presses.pointer.down) app.orbiting = false;
    const bool looking = steer_look(app, presses);
    app.look.shown = ui::approach(app.look.shown, app.look.on ? 1.0f : 0.0f, dt, list.theme().look_time);
    app.notice.age += dt;
    app.net->update(dt);

    if (app.backdrop && app.game.finished()) show_backdrop(app);
    app.game.update(game_input(app, controls, screen_size), dt);

    const Screen screen = top(app).screen;
    const float fade_in = screen == Screen::Match ? 1.0f : ui::smooth(app.age / list.theme().fade_time);
    list.set_opacity(fade_in * (1.0f - ui::smooth(app.look.shown)));
    kScreens[index_of(screen)].run(app, looking ? ui::NavInput{} : presses, list);
    list.set_opacity(1.0f);
    draw_look_hints(app, list);
    if (presses.pointer.present && top(app).screen != Screen::Match) ui::draw(list, ui::Cursor{presses.pointer.at, presses.pointer.down});
}

void look_around(App& app) {
    app.look.on = true;
    app.game.centre_room(true);
    app.look.restore_camera = top(app).screen == Screen::Pause && app.game.camera() != game::CameraStyle::Free;
    if (app.look.restore_camera) app.game.set_camera(game::CameraStyle::Free);
}

int navigate(App& app, std::span<const ui::Rect> items, ui::Dir move, const ui::NavInput& in, ui::ItemMask enabled) {
    const int before = app.focus.current();
    const int tapped = app.focus.point(items, in.pointer, enabled);
    app.focus.move(items, move, enabled);
    app.focus.update(items.size(), app.dt, ui::kTheme.focus_time);
    const int chosen = tapped >= 0 ? tapped : in.ok && ui::enabled(enabled, app.focus.current()) ? app.focus.current() : -1;
    if (chosen >= 0) app.play(Cue::Confirm);
    else if (app.focus.current() != before) app.play(Cue::Move);
    return chosen;
}

std::span<const std::string_view> debug_screens() { return kDebugScreens; }

}
