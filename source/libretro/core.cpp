#include <algorithm>
#include <vector>
#include <array>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>

#include <libretro.h>

#include "t6club/app/app.hpp"
#include "t6club/audio/events.hpp"
#include "t6club/audio/mixer.hpp"
#include "t6club/audio/stepper.hpp"
#include "t6club/game/game.hpp"
#include "t6club/libretro/rooms_net.hpp"
#include "t6club/assets/files.hpp"
#include "t6club/assets/manifest.hpp"
#include "t6club/assets/asset_set.hpp"
#include "t6club/render/renderer.hpp"
#include "t6club/render/ui_assets.hpp"
#include "t6club/ui/draw_list.hpp"
#include "t6club/ui/typography.hpp"

namespace {

using namespace T6;
using render::Renderer;

struct Resolution {
    unsigned width;
    unsigned height;
};

constexpr Resolution kDefaultResolution{1280, 720};
constexpr Resolution kMaxResolution{assets::kMaxSide, assets::kMaxSide};
constexpr double kFramesPerSecond = 60.0;
constexpr float kStickDeadZone = 0.15f;
constexpr float kNavStick = 0.5f;
constexpr float kPointerRange = 32767.0f;
constexpr std::chrono::milliseconds kShapeSettle{300};

// While a slider is being held in the fitting room the body is reshaped as a draft (no simplification) as often as the last one took; once
// the value has been still for kShapeSettle, or the room is left, the final mesh replaces it. Anywhere else a change is final at once.
struct Runtime {
    Runtime(game::Game session, assets::AssetSet content, Resolution resolution, std::array<game::Proportions, 2> shown)
        : session{std::move(session)}, content{std::move(content)}, resolution{resolution}, shown{shown} {}

    game::Game session;
    assets::AssetSet content;
    Resolution resolution;
    assets::Orientation orientation = assets::Orientation::Auto;
    std::unique_ptr<Renderer> renderer;
    std::array<game::Proportions, 2> shown;
    std::array<bool, 2> polished{true, true};
    std::array<game::Proportions, 2> pending;
    std::chrono::steady_clock::time_point changed_at{};
    std::chrono::steady_clock::time_point shape_ready_at{};

    std::unique_ptr<audio::Mixer> sound;
    std::array<audio::Stepper, 2> steppers;
    unsigned heard_events = 0;
    std::uint32_t sound_seed = 1;

    ui::Typography typography;
    ui::DrawList list;
    render::UiAssets interface;
    std::unique_ptr<app::App> flow;
    settings::Settings settings;
    std::string settings_path;
};

retro_environment_t environment = nullptr;
retro_video_refresh_t video_refresh = nullptr;
retro_audio_sample_batch_t audio_batch = nullptr;
retro_input_poll_t input_poll = nullptr;
retro_input_state_t input_state = nullptr;
retro_log_printf_t log_printf = nullptr;
// What a mouse without an absolute position has moved so far, kept as a place on the screen.
base::Pointer mouse_position;
bool mouse_seen = false;
bool pointer_seen = false;
retro_hw_render_callback hardware{};
std::unique_ptr<Runtime> runtime;

void log(retro_log_level level, const std::string& message) {
    if (log_printf) {
        log_printf(level, "[t6club] %s\n", message.c_str());
    } else {
        std::fprintf(stderr, "[t6club] %s\n", message.c_str());
    }
}

constexpr const char* kCoreName = "T6 Club";
constexpr const char* kCoreVersion = "0.1";

Resolution read_resolution() {
    retro_variable variable{"t6club-resolution", nullptr};
    unsigned width = 0;
    unsigned height = 0;
    if (environment(RETRO_ENVIRONMENT_GET_VARIABLE, &variable) && variable.value &&
        std::sscanf(variable.value, "%ux%u", &width, &height) == 2 && width >= assets::kMinSide && height >= assets::kMinSide &&
        width <= kMaxResolution.width && height <= kMaxResolution.height) {
        return {width, height};
    }
    return kDefaultResolution;
}

assets::Orientation read_orientation() {
    retro_variable variable{"t6club-orientation", nullptr};
    if (environment(RETRO_ENVIRONMENT_GET_VARIABLE, &variable) && variable.value) return assets::parse_orientation(variable.value).value_or(assets::Orientation::Auto);
    return assets::Orientation::Auto;
}

std::string read_debug() {
    retro_variable variable{"t6club-debug", nullptr};
    if (environment(RETRO_ENVIRONMENT_GET_VARIABLE, &variable) && variable.value && std::string_view{variable.value} != "off") return variable.value;
    return {};
}

// A frontend with rooms (dopo) answers the lobby call and the game makes the matches itself; RetroArch does not, and its Netplay menu does.
app::Link read_link() { return libretro::RoomsNet::offered(environment) ? app::Link::Rooms : app::Link::Stock; }

bool read_switch(const char* key) {
    retro_variable variable{key, nullptr};
    if (environment(RETRO_ENVIRONMENT_GET_VARIABLE, &variable) && variable.value) return std::string_view{variable.value} != "disabled";
    return true;
}

bool read_player2() { return read_switch("t6club-player2"); }

bool read_multiplayer() { return read_switch("t6club-multiplayer"); }

std::string option_line(const char* label, std::vector<std::string> values, const std::string& preferred) {
    if (!preferred.empty()) {
        values.erase(std::remove(values.begin(), values.end(), preferred), values.end());
        values.insert(values.begin(), preferred);
    }
    std::string text = std::string{label} + "; ";
    for (std::size_t i = 0; i < values.size(); ++i) text += (i ? "|" : "") + values[i];
    return text;
}

constexpr std::array<std::string_view, 6> kOrientationNames{"auto", "portrait", "landscape", "flip", "portrait-flip", "landscape-flip"};

// The first value of an option is the one the frontend starts with, so the content file's [core.options] become the defaults: a value the
// player picked in the frontend still wins. Called again once the content file is read, with what it asked for.
void declare_options(const assets::Manifest* manifest) {
    std::string resolution;
    std::string orientation;
    std::string player2;
    std::string multiplayer;
    std::string debug;
    if (manifest) {
        if (manifest->resolution) resolution = std::to_string(manifest->resolution->width) + "x" + std::to_string(manifest->resolution->height);
        if (manifest->orientation) {
            for (const std::string_view name : kOrientationNames) {
                if (assets::parse_orientation(name) == manifest->orientation) orientation = name;
            }
        }
        if (manifest->player2) player2 = *manifest->player2 ? "enabled" : "disabled";
        if (manifest->multiplayer) multiplayer = *manifest->multiplayer ? "enabled" : "disabled";
        debug = manifest->debug;
    }
    std::vector<std::string> screens{"off"};
    for (const std::string_view name : app::debug_screens()) screens.emplace_back(name);
    std::vector<std::string> orientations;
    for (const std::string_view name : kOrientationNames) orientations.emplace_back(name);

    static std::array<std::string, 5> lines;
    lines[0] = option_line("Internal resolution", {"1280x720", "1920x1080", "960x540", "640x360", "720x1280", "1080x1920", "800x800"}, resolution);
    lines[1] = option_line("Orientation", orientations, orientation);
    lines[2] = option_line("Local 1P vs 2P", {"enabled", "disabled"}, player2);
    lines[3] = option_line("Debug screen", screens, debug);
    lines[4] = option_line("Multiplayer", {"enabled", "disabled"}, multiplayer);
    static std::array<retro_variable, 6> variables;
    variables = {{{"t6club-resolution", lines[0].c_str()},
                  {"t6club-orientation", lines[1].c_str()},
                  {"t6club-player2", lines[2].c_str()},
                  {"t6club-debug", lines[3].c_str()},
                  {"t6club-multiplayer", lines[4].c_str()},
                  {nullptr, nullptr}}};
    environment(RETRO_ENVIRONMENT_SET_VARIABLES, variables.data());
}

float aspect_of(Resolution resolution) { return static_cast<float>(resolution.width) / static_cast<float>(resolution.height); }

// Quarter turns, counter-clockwise, the picture is turned by: a quarter when the layout asked for is the other shape than the frame, and
// another two for the Flipped orientations.
int turn_by(assets::Orientation orientation, Resolution frame) {
    using assets::Orientation;
    const bool wide = frame.width > frame.height;
    const bool tall = frame.height > frame.width;
    switch (orientation) {
        case Orientation::Portrait: return wide ? 1 : 0;
        case Orientation::Landscape: return tall ? 1 : 0;
        case Orientation::Flip: return 2;
        case Orientation::PortraitFlipped: return wide ? 3 : 2;
        case Orientation::LandscapeFlipped: return tall ? 3 : 2;
        case Orientation::Auto: break;
    }
    return 0;
}

// The size the layout is made for: the frame's, or its sides swapped when the picture is turned.
Resolution layout_of(Resolution frame, int turn) { return (turn & 1) != 0 ? Resolution{frame.height, frame.width} : frame; }

int turn_now() { return runtime ? turn_by(runtime->orientation, runtime->resolution) : 0; }

retro_game_geometry geometry_of(Resolution resolution) {
    retro_game_geometry geometry{};
    geometry.base_width = resolution.width;
    geometry.base_height = resolution.height;
    geometry.max_width = kMaxResolution.width;
    geometry.max_height = kMaxResolution.height;
    geometry.aspect_ratio = aspect_of(resolution);
    return geometry;
}

void RETRO_CALLCONV context_reset() {
    if (!runtime) return;

    render::gl::Api api;
    if (const char* missing = render::gl::load(api, hardware.get_proc_address)) {
        log(RETRO_LOG_ERROR, std::string{"missing GL entry point "} + missing);
        return;
    }
    if (const auto* name = api.GetString(render::gl::kRenderer)) {
        log(RETRO_LOG_INFO, std::string{"GL renderer: "} + reinterpret_cast<const char*>(name));
    }

    auto renderer = std::make_unique<Renderer>(api);
    if (auto ready = renderer->initialize(runtime->content, runtime->settings); !ready) {
        log(RETRO_LOG_ERROR, ready.error().message);
        return;
    }
    if (runtime->flow) {
        if (auto ready = renderer->initialize_ui(runtime->interface.shaders); !ready) log(RETRO_LOG_ERROR, ready.error().message);
    }
    runtime->renderer = std::move(renderer);
}

void RETRO_CALLCONV context_destroy() {
    if (runtime && runtime->renderer) runtime->renderer->release();
    if (runtime) runtime->renderer.reset();
}

bool negotiate_hardware_render() {
    unsigned preferred = RETRO_HW_CONTEXT_NONE;
    if (!environment(RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER, &preferred) ||
        (preferred != RETRO_HW_CONTEXT_OPENGL && preferred != RETRO_HW_CONTEXT_OPENGLES2)) {
        preferred = RETRO_HW_CONTEXT_OPENGLES2;
    }

    hardware = {};
    hardware.context_type = static_cast<retro_hw_context_type>(preferred);
    hardware.context_reset = context_reset;
    hardware.context_destroy = context_destroy;
    hardware.depth = true;
    hardware.bottom_left_origin = true;

    if (environment(RETRO_ENVIRONMENT_SET_HW_RENDER, &hardware)) return true;

    hardware.context_type = preferred == RETRO_HW_CONTEXT_OPENGLES2 ? RETRO_HW_CONTEXT_OPENGL : RETRO_HW_CONTEXT_OPENGLES2;
    return environment(RETRO_ENVIRONMENT_SET_HW_RENDER, &hardware);
}

bool held(unsigned button, unsigned port = 0) { return input_state(port, RETRO_DEVICE_JOYPAD, 0, button) != 0; }

bool key(unsigned code) { return input_state(0, RETRO_DEVICE_KEYBOARD, 0, code) != 0; }

float stick(unsigned index, unsigned axis, unsigned port = 0) {
    const float value = static_cast<float>(input_state(port, RETRO_DEVICE_ANALOG, index, axis)) / 32767.0f;
    return value > -kStickDeadZone && value < kStickDeadZone ? 0.0f : value;
}

float axis_of(bool negative, bool positive, float analog) {
    return base::clamp(static_cast<float>(positive) - static_cast<float>(negative) + analog, -1.0f, 1.0f);
}

game::PadState read_pad(unsigned port) {
    game::PadState pad;
    pad.dpad_left = held(RETRO_DEVICE_ID_JOYPAD_LEFT, port);
    pad.dpad_right = held(RETRO_DEVICE_ID_JOYPAD_RIGHT, port);
    pad.dpad_up = held(RETRO_DEVICE_ID_JOYPAD_UP, port);
    pad.dpad_down = held(RETRO_DEVICE_ID_JOYPAD_DOWN, port);
    pad.stick_x = axis_of(false, false, stick(RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X, port));
    pad.stick_y = axis_of(false, false, -stick(RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y, port));
    pad.action = held(RETRO_DEVICE_ID_JOYPAD_A, port);
    pad.strong = held(RETRO_DEVICE_ID_JOYPAD_B, port);
    pad.light = held(RETRO_DEVICE_ID_JOYPAD_X, port);
    pad.block = held(RETRO_DEVICE_ID_JOYPAD_Y, port);
    pad.jump = held(RETRO_DEVICE_ID_JOYPAD_L, port);
    pad.malice = held(RETRO_DEVICE_ID_JOYPAD_R, port);
    pad.start = held(RETRO_DEVICE_ID_JOYPAD_START, port);
    return pad;
}

bool held_on_any_port(unsigned button) {
    for (unsigned port = 0; port < game::kPadPorts; ++port) {
        if (held(button, port)) return true;
    }
    return false;
}

bool stick_past(unsigned axis, float direction) {
    for (unsigned port = 0; port < game::kPadPorts; ++port) {
        if (stick(RETRO_DEVICE_INDEX_ANALOG_LEFT, axis, port) * direction > kNavStick) return true;
    }
    return false;
}

// RetroArch maps a keyboard and a remote onto the pad, so the pad is all the menus read, plus SELECT and Backspace as Back, R3 and C as look around
// (Escape is the frontend's own). Either pad drives a menu.
ui::Nav read_nav() {
    ui::Nav nav;
    nav.up = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_UP) || stick_past(RETRO_DEVICE_ID_ANALOG_Y, -1.0f);
    nav.down = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_DOWN) || stick_past(RETRO_DEVICE_ID_ANALOG_Y, 1.0f);
    nav.left = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_LEFT) || stick_past(RETRO_DEVICE_ID_ANALOG_X, -1.0f);
    nav.right = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_RIGHT) || stick_past(RETRO_DEVICE_ID_ANALOG_X, 1.0f);
    nav.ok = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_A) || held_on_any_port(RETRO_DEVICE_ID_JOYPAD_B) || held_on_any_port(RETRO_DEVICE_ID_JOYPAD_START);
    nav.back = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_X) || held_on_any_port(RETRO_DEVICE_ID_JOYPAD_Y) ||
               held_on_any_port(RETRO_DEVICE_ID_JOYPAD_SELECT) || key(RETROK_BACKSPACE);
    nav.previous = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_L);
    nav.next = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_R);
    nav.look = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_R3) || key(RETROK_c);
    return nav;
}

float unit_of(int value) { return base::clamp((static_cast<float>(value) + kPointerRange) / (2.0f * kPointerRange), 0.0f, 1.0f); }

// The frontend's pointer: a touch screen, or the desktop mouse, which RetroArch reports as a pointer over the video viewport (not the
// window) with its place always valid but a count of 0 until a button is down. Only when the frontend has no pointer at all, and has
// not shown any life in it, does a mouse that reports how far it moved stand in: its place is accumulated, so it drifts from the real
// cursor and is flagged `relative` for the menus to ignore.
base::Pointer read_pointer_place() {
    const auto pointer = [](unsigned id) { return static_cast<int>(input_state(0, RETRO_DEVICE_POINTER, 0, id)); };
    const int x = pointer(RETRO_DEVICE_ID_POINTER_X);
    const int y = pointer(RETRO_DEVICE_ID_POINTER_Y);
    const bool pressed = pointer(RETRO_DEVICE_ID_POINTER_PRESSED) != 0;
    base::Pointer out;
    if (pointer(RETRO_DEVICE_ID_POINTER_COUNT) > 0 || pressed || x != 0 || y != 0) pointer_seen = true;
    if (pointer_seen) {
        out.x = unit_of(x);
        out.y = unit_of(y);
        const base::Pointer frame = out;
        switch (turn_now()) {
            case 1: out.x = 1.0f - frame.y; out.y = frame.x; break;
            case 2: out.x = 1.0f - frame.x; out.y = 1.0f - frame.y; break;
            case 3: out.x = frame.y; out.y = 1.0f - frame.x; break;
            default: break;
        }
        out.present = pointer(RETRO_DEVICE_ID_POINTER_IS_OFFSCREEN) == 0;
        out.down = out.present && pressed;
        static base::PointerSettler settler;
        return settler.settle(out);
    }
    const auto mouse = [](unsigned id) { return static_cast<int>(input_state(0, RETRO_DEVICE_MOUSE, 0, id)); };
    const int dx = mouse(RETRO_DEVICE_ID_MOUSE_X);
    const int dy = mouse(RETRO_DEVICE_ID_MOUSE_Y);
    const bool left = mouse(RETRO_DEVICE_ID_MOUSE_LEFT) != 0;
    if (!mouse_seen && (dx != 0 || dy != 0 || left)) {
        mouse_seen = true;
        mouse_position.x = 0.5f;
        mouse_position.y = 0.5f;
    }
    if (!mouse_seen) return out;
    const Resolution size = runtime ? runtime->resolution : kDefaultResolution;
    const float moved_x = static_cast<float>(dx) / static_cast<float>(size.width);
    const float moved_y = static_cast<float>(dy) / static_cast<float>(size.height);
    constexpr std::array<std::array<float, 4>, 4> kSteps{{{1, 0, 0, 1}, {0, -1, 1, 0}, {-1, 0, 0, -1}, {0, 1, -1, 0}}};
    const std::array<float, 4>& way = kSteps[static_cast<std::size_t>(turn_now() & 3)];
    const float step_x = way[0] * moved_x + way[1] * moved_y;
    const float step_y = way[2] * moved_x + way[3] * moved_y;
    mouse_position.x = base::clamp(mouse_position.x + step_x, 0.0f, 1.0f);
    mouse_position.y = base::clamp(mouse_position.y + step_y, 0.0f, 1.0f);
    mouse_position.present = true;
    mouse_position.down = left;
    mouse_position.relative = true;
    return mouse_position;
}

// The place of the pointer and how far the mouse wheel turned this frame: positive is down, in notches.
base::Pointer read_pointer() {
    base::Pointer out = read_pointer_place();
    const auto wheel = [](unsigned id) { return static_cast<int>(input_state(0, RETRO_DEVICE_MOUSE, 0, id)); };
    out.wheel = wheel(RETRO_DEVICE_ID_MOUSE_WHEELDOWN) - wheel(RETRO_DEVICE_ID_MOUSE_WHEELUP);
    return out;
}

game::Input read_input() {
    game::Input input;
    for (unsigned port = 0; port < game::kPadPorts; ++port) input.pads[port] = read_pad(port);
    input.orbit = axis_of(false, false, stick(RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X));
    input.tilt = axis_of(false, false, -stick(RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y));
    input.zoom = axis_of(held(RETRO_DEVICE_ID_JOYPAD_L2) || key(RETROK_PAGEUP), held(RETRO_DEVICE_ID_JOYPAD_R2) || key(RETROK_PAGEDOWN), 0.0f);
    input.pick_home_skin = key(RETROK_h);
    input.pick_away_skin = held(RETRO_DEVICE_ID_JOYPAD_B);
    input.tune_next_player = held(RETRO_DEVICE_ID_JOYPAD_X);
    input.tune_next_trait = held(RETRO_DEVICE_ID_JOYPAD_Y);
    input.tune_down = held(RETRO_DEVICE_ID_JOYPAD_L);
    input.tune_up = held(RETRO_DEVICE_ID_JOYPAD_R);
    input.toggle_skirt = held(RETRO_DEVICE_ID_JOYPAD_SELECT);
    input.fit_home = key(RETROK_1);
    input.fit_away = key(RETROK_2);
    input.adjust[static_cast<std::size_t>(game::Trait::Silhouette)] = axis_of(key(RETROK_q), key(RETROK_w), 0.0f);
    input.adjust[static_cast<std::size_t>(game::Trait::Bust)] = axis_of(key(RETROK_a), key(RETROK_s), 0.0f);
    input.adjust[static_cast<std::size_t>(game::Trait::Glutes)] = axis_of(key(RETROK_z), key(RETROK_x), 0.0f);
    input.adjust[static_cast<std::size_t>(game::Trait::Arms)] = axis_of(key(RETROK_COMMA), key(RETROK_PERIOD), 0.0f);
    input.aggression_up = key(RETROK_v) || held(RETRO_DEVICE_ID_JOYPAD_R3);
    input.aggression_down = key(RETROK_c) || held(RETRO_DEVICE_ID_JOYPAD_L3);
    return input;
}

app::Controls read_controls() {
    app::Controls controls;
    const base::Pointer pointer = read_pointer();
    controls.nav = read_nav();
    if (!pointer.relative) controls.nav.pointer = pointer;
    controls.start = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_START);
    controls.input = read_input();
    controls.input.pointer = pointer;
    return controls;
}

const char* contact_name(game::Contact contact) {
    switch (contact) {
        case game::Contact::Perfect: return "perfect";
        case game::Contact::Good: return "good";
        case game::Contact::Poor: return "poor";
        case game::Contact::Body: return "body hit";
        case game::Contact::Whiff: return "whiff";
        case game::Contact::None: break;
    }
    return "none";
}

void report_events() {
    static unsigned reported = 0;
    const game::Rally& rally = runtime->session.rally();
    if (rally.events() == reported) return;
    reported = rally.events();
    const game::Event& event = rally.last_event();
    log(RETRO_LOG_INFO, std::string{event.side == game::Side::Home ? "home " : "away "} + contact_name(event.contact));
}

constexpr float kSampleRate = 44100.0f;
constexpr std::size_t kAudioFrames = static_cast<std::size_t>(kSampleRate / static_cast<float>(kFramesPerSecond));

void set_volumes() {
    Runtime& state = *runtime;
    if (!state.sound) return;
    for (std::size_t i = 0; i < settings::kChannelCount; ++i) state.sound->set_volume(static_cast<audio::Channel>(i), state.settings.volume[i]);
}

constexpr std::array<audio::Sound, 6> kCueSounds{audio::Sound::MenuMove, audio::Sound::Confirm, audio::Sound::Back, audio::Sound::PointScored, audio::Sound::GamePoint, audio::Sound::MatchPoint};

// The sounds of this frame: the ball's touches, the strokes, the shoes and whatever the interface asked for.
void make_sounds() {
    Runtime& state = *runtime;
    if (!state.sound) return;
    audio::Mixer& mixer = *state.sound;
    const game::Rally& rally = state.session.rally();
    const auto seed = [&state] { return state.sound_seed += 2654435761u; };
    constexpr float kFar = audio::kTableLength;

    if (rally.events() != state.heard_events) {
        state.heard_events = rally.events();
        const game::Event& event = rally.last_event();
        const game::Ball& ball = rally.ball();
        const std::size_t move = rally.last_move(event.side);
        const float strength = std::clamp(0.3f + 0.8f * game::kMoves[move].difficulty, 0.0f, 1.0f);
        const bool near_side = event.side == game::Side::Home;
        const int contact = static_cast<int>(event.contact);
        if (contact >= static_cast<int>(game::Contact::Perfect) && contact <= static_cast<int>(game::Contact::Poor)) {
            audio::paddle_hit(mixer, ball.position.x, near_side, strength, ball.velocity.length(), static_cast<audio::Contact>(contact - 1), seed());
        }
    }
    for (const game::Bounce& bounce : rally.bounces()) {
        const bool near_side = bounce.z > 0.0f;
        if (bounce.touch == game::Touch::Table) audio::table_bounce(mixer, bounce.x, near_side, bounce.speed, seed());
        else mixer.play(bounce.touch == game::Touch::Net ? audio::Sound::NetCord : audio::Sound::FloorBounce,
                        {.x = bounce.x, .distance = near_side ? 0.0f : kFar, .velocity = std::clamp(bounce.speed / audio::kFastBall, 0.0f, 1.0f), .seed = seed()});
    }
    for (game::Side side : game::kSides) {
        state.steppers[game::index_of(side)].update(mixer, state.session.friction(side), state.session.body(side).x, side == game::Side::Home ? 0.0f : kFar, seed());
    }
    if (state.flow) {
        for (app::Cue cue : state.flow->take_cues()) mixer.play(kCueSounds[static_cast<std::size_t>(cue)], {.seed = seed()});
    }
}

void send_audio() {
    Runtime& state = *runtime;
    if (!audio_batch) return;
    static std::array<std::int16_t, 2 * kAudioFrames> buffer;
    if (state.sound) state.sound->render(buffer.data(), kAudioFrames);
    else buffer.fill(0);
    audio_batch(buffer.data(), kAudioFrames);
}

void report_moves() {
    static unsigned reported = 0;
    const game::Rally& rally = runtime->session.rally();
    if (rally.moves() == reported) return;
    reported = rally.moves();
    const game::Side side = rally.last_mover();
    char line[160];
    std::snprintf(line, sizeof line, "%s %s | aggression %.2f fairplay %.2f antigame %.2f", side == game::Side::Home ? "home" : "away",
                  game::kMoves[rally.last_move(side)].name, rally.aggression(side), rally.fairplay(side), rally.antigame(side));
    log(RETRO_LOG_INFO, line);
}

void refresh_shapes() {
    Runtime& state = *runtime;
    const auto now = std::chrono::steady_clock::now();
    const std::array<game::Proportions, 2> wanted{state.session.match().player(game::Side::Home).appearance.shape, state.session.match().player(game::Side::Away).appearance.shape};
    if (wanted != state.pending) {
        state.pending = wanted;
        state.changed_at = now;
    }
    const bool settled = !state.session.fitting() || now - state.changed_at >= kShapeSettle;
    if (now < state.shape_ready_at) return;

    bool reshaped = false;
    for (game::Side side : game::kSides) {
        const std::size_t i = game::index_of(side);
        const bool current = wanted[i] == state.shown[i];
        if (current && (state.polished[i] || !settled)) continue;

        state.shown[i] = wanted[i];
        state.polished[i] = settled;
        reshaped = true;
        if (auto shaped = assets::shape_character(state.content, side, wanted[i], settled ? assets::Detail::Final : assets::Detail::Draft); !shaped) {
            log(RETRO_LOG_ERROR, shaped.error().message);
            continue;
        }
        if (state.renderer) state.renderer->update_mesh(game::character_model(side), state.content[game::character_model(side)]);
    }
    if (!reshaped) return;
    const auto done = std::chrono::steady_clock::now();
    state.shape_ready_at = done + (done - now);
}

// The frontend's save directory is the only place a core may write; without one the options last for the session.
std::string settings_path_of() {
    const char* directory = nullptr;
    if (!environment(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &directory) || !directory || !*directory) return {};
    return assets::join_path(directory, "t6club-settings.txt");
}

// The language the frontend runs in, as a code of assets/i18n; what a first run starts the language choice on (English when unknown).
std::string frontend_language() {
    unsigned language = RETRO_LANGUAGE_ENGLISH;
    if (!environment(RETRO_ENVIRONMENT_GET_LANGUAGE, &language)) return "en-US";
    return language == RETRO_LANGUAGE_PORTUGUESE_BRAZIL || language == RETRO_LANGUAGE_PORTUGUESE_PORTUGAL ? "pt-BR" : "en-US";
}

settings::Settings load_settings(const std::string& path) {
    settings::Settings defaults;
    defaults.language = frontend_language();
    if (path.empty()) return defaults;
    auto text = assets::read_file(path);
    return text ? settings::parse(*text) : defaults;
}

void save_settings(const std::string& path, const settings::Settings& value) {
    if (path.empty()) return;
    FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) {
        log(RETRO_LOG_WARN, "cannot write " + path);
        return;
    }
    const std::string text = settings::to_text(value);
    std::fwrite(text.data(), 1, text.size(), file);
    std::fclose(file);
}

void apply_settings() {
    Runtime& state = *runtime;
    state.settings = state.flow->settings();
    state.session.set_bounce(state.settings.bounce == settings::Bounce::On);
    set_volumes();
    if (auto applied = assets::apply(state.content, state.settings); !applied) log(RETRO_LOG_ERROR, applied.error().message);
    if (state.renderer) {
        if (auto applied = state.renderer->apply(state.settings, state.content); !applied) log(RETRO_LOG_ERROR, applied.error().message);
    }
    save_settings(state.settings_path, state.settings);
}

void start_interface(const std::string& directory) {
    Runtime& state = *runtime;
    auto interface = render::load_ui_assets(directory);
    if (!interface) {
        log(RETRO_LOG_ERROR, interface.error().message);
        return;
    }
    if (auto loaded = state.typography.load(interface->fonts); !loaded) {
        log(RETRO_LOG_ERROR, loaded.error().message);
        return;
    }
    state.interface = std::move(*interface);

    const auto known = app::debug_screens();
    const std::string debug = read_debug();
    if (!debug.empty() && std::find(known.begin(), known.end(), debug) == known.end()) {
        log(RETRO_LOG_WARN, std::string{assets::kKeyPrefix} + "debug '" + debug + "' is not a screen, opening the title");
    }
    const bool first_run = !state.settings_path.empty() && !assets::read_file(state.settings_path);
    const app::Link link = read_link();
    state.flow = std::make_unique<app::App>(state.session, app::Options{directory, debug, read_player2(), read_multiplayer(), first_run, link}, state.settings);
    if (link != app::Link::None && debug.empty()) state.flow->net = std::make_unique<libretro::RoomsNet>(environment, kCoreName, kCoreVersion, link == app::Link::Stock);
}

}

extern "C" {

RETRO_API void retro_set_environment(retro_environment_t callback) {
    environment = callback;

    declare_options(nullptr);
    libretro::RoomsNet::register_packets(callback);

    retro_log_callback logging{};
    if (callback(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &logging)) log_printf = logging.log;
}

RETRO_API void retro_set_video_refresh(retro_video_refresh_t callback) { video_refresh = callback; }
RETRO_API void retro_set_audio_sample(retro_audio_sample_t) {}
RETRO_API void retro_set_audio_sample_batch(retro_audio_sample_batch_t callback) { audio_batch = callback; }
RETRO_API void retro_set_input_poll(retro_input_poll_t callback) { input_poll = callback; }
RETRO_API void retro_set_input_state(retro_input_state_t callback) { input_state = callback; }

RETRO_API void retro_init() {}
RETRO_API void retro_deinit() {}
RETRO_API unsigned retro_api_version() { return RETRO_API_VERSION; }

RETRO_API void retro_get_system_info(retro_system_info* info) {
    *info = {};
    info->library_name = kCoreName;
    info->library_version = kCoreVersion;
    info->valid_extensions = "toml";
    info->need_fullpath = true;
    info->block_extract = true;
}

RETRO_API void retro_get_system_av_info(retro_system_av_info* info) {
    *info = {};
    info->geometry = geometry_of(runtime ? runtime->resolution : kDefaultResolution);
    info->timing.fps = kFramesPerSecond;
    info->timing.sample_rate = static_cast<double>(kSampleRate);
}

RETRO_API void retro_set_controller_port_device(unsigned, unsigned) {}
RETRO_API void retro_reset() {}

RETRO_API bool retro_load_game(const retro_game_info* content) {
    if (!content || !content->path) {
        log(RETRO_LOG_ERROR, "content required: open assets/t6club.toml");
        return false;
    }

    auto pixel_format = RETRO_PIXEL_FORMAT_XRGB8888;
    environment(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &pixel_format);
    if (!negotiate_hardware_render()) {
        log(RETRO_LOG_ERROR, "frontend offers no GL/GLES2 context");
        return false;
    }

    const std::string directory = assets::directory_of(content->path);
    auto manifest = assets::read_file(content->path);
    if (!manifest) {
        log(RETRO_LOG_ERROR, manifest.error().message);
        return false;
    }
    auto parsed = assets::parse_manifest(*manifest);
    if (!parsed) {
        log(RETRO_LOG_ERROR, parsed.error().message);
        return false;
    }

    game::Match match{parsed->roster};
    const auto started = std::chrono::steady_clock::now();
    const std::string settings_path = settings_path_of();
    const settings::Settings initial = load_settings(settings_path);
    auto loaded_assets = assets::load_assets(directory, *parsed, match.court(), initial);
    if (!loaded_assets) {
        log(RETRO_LOG_ERROR, loaded_assets.error().message);
        return false;
    }

    const auto loaded = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started);
    const assets::MeshData& character = (*loaded_assets)[game::ModelId::CharacterAway];
    log(RETRO_LOG_INFO, "assets loaded in " + std::to_string(loaded.count()) + " ms, character mesh " + std::to_string(character.vertices.size()) +
                            " vertices / " + std::to_string(character.indices.size() / 3) + " triangles");

    for (const std::string& warning : parsed->warnings) log(RETRO_LOG_WARN, warning);
    declare_options(&*parsed);
    const Resolution resolution = read_resolution();
    runtime = std::make_unique<Runtime>(game::Game{match, loaded_assets->skeleton}, std::move(*loaded_assets), resolution,
                                        std::array<game::Proportions, 2>{parsed->roster.home.shape, parsed->roster.away.shape});
    runtime->orientation = read_orientation();
    runtime->settings = initial;
    runtime->sound = std::make_unique<audio::Mixer>(kSampleRate);
    for (audio::Stepper& stepper : runtime->steppers) stepper.set_limits(parsed->sound.squeak_min, parsed->sound.squeak_full);
    set_volumes();
    runtime->session.set_bounce(initial.bounce == settings::Bounce::On);
    runtime->settings_path = settings_path;
    runtime->session.set_aspect(aspect_of(layout_of(resolution, turn_now())));
    mouse_seen = false;
    pointer_seen = false;
    start_interface(directory);
    return true;
}

RETRO_API bool retro_load_game_special(unsigned, const retro_game_info*, size_t) { return false; }
RETRO_API void retro_unload_game() { runtime.reset(); }

RETRO_API void retro_run() {
    if (!runtime) return;

    bool options_changed = false;
    if (environment(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &options_changed) && options_changed) {
        if (runtime->flow) {
            runtime->flow->options.player2 = read_player2();
            runtime->flow->options.multiplayer = read_multiplayer();
        }
        const Resolution wanted = read_resolution();
        const assets::Orientation orientation = read_orientation();
        if (wanted.width != runtime->resolution.width || wanted.height != runtime->resolution.height || orientation != runtime->orientation) {
            const bool resized = wanted.width != runtime->resolution.width || wanted.height != runtime->resolution.height;
            runtime->resolution = wanted;
            runtime->orientation = orientation;
            runtime->session.set_aspect(aspect_of(layout_of(wanted, turn_now())));
            if (resized) {
                retro_game_geometry geometry = geometry_of(wanted);
                environment(RETRO_ENVIRONMENT_SET_GEOMETRY, &geometry);
            }
        }
    }

    input_poll();
    const auto [width, height] = runtime->resolution;
    const int turn = turn_now();
    const auto [layout_width, layout_height] = layout_of(runtime->resolution, turn);
    constexpr float kStep = static_cast<float>(1.0 / kFramesPerSecond);
    if (runtime->flow) {
        runtime->list.begin(runtime->typography, static_cast<int>(layout_width), static_cast<int>(layout_height));
        app::frame(*runtime->flow, read_controls(), kStep, runtime->list);
        if (runtime->flow->settings_changed()) apply_settings();
    } else {
        game::Input input = read_input();
        input.pointer = read_pointer();
        runtime->session.update(input, kStep);
    }
    refresh_shapes();
    report_events();
    report_moves();
    make_sounds();
    send_audio();

    if (!runtime->renderer) {
        video_refresh(nullptr, width, height, 0);
        return;
    }
    const render::RenderTarget target{static_cast<unsigned>(hardware.get_current_framebuffer()), static_cast<int>(width), static_cast<int>(height), turn};
    runtime->renderer->draw(runtime->session.scene(), target);
    if (runtime->flow) runtime->renderer->draw(runtime->list, target);
    video_refresh(RETRO_HW_FRAME_BUFFER_VALID, width, height, 0);
}

RETRO_API unsigned retro_get_region() { return RETRO_REGION_NTSC; }
RETRO_API size_t retro_serialize_size() { return 0; }
RETRO_API bool retro_serialize(void*, size_t) { return false; }
RETRO_API bool retro_unserialize(const void*, size_t) { return false; }
RETRO_API void retro_cheat_reset() {}
RETRO_API void retro_cheat_set(unsigned, bool, const char*) {}
RETRO_API void* retro_get_memory_data(unsigned) { return nullptr; }
RETRO_API size_t retro_get_memory_size(unsigned) { return 0; }

}
