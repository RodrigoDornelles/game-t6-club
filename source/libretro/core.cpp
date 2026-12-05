#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>

#include <libretro.h>

#include "app/app.hpp"
#include "game/game.hpp"
#include "assets/files.hpp"
#include "assets/manifest.hpp"
#include "assets/asset_set.hpp"
#include "render/renderer.hpp"
#include "render/ui_assets.hpp"
#include "ui/draw_list.hpp"
#include "ui/typography.hpp"

namespace {

using namespace pingping;
using render::Renderer;

struct Resolution {
    unsigned width;
    unsigned height;
};

constexpr Resolution kDefaultResolution{1280, 720};
constexpr Resolution kMaxResolution{1920, 1080};
constexpr double kFramesPerSecond = 60.0;
constexpr float kStickDeadZone = 0.15f;
constexpr float kNavStick = 0.5f;
constexpr std::chrono::milliseconds kShapeSettle{300};

// While a slider is being held in the fitting room the body is reshaped as a draft (no simplification) as often as the last one took; once
// the value has been still for kShapeSettle, or the room is left, the final mesh replaces it. Anywhere else a change is final at once.
struct Runtime {
    Runtime(game::Game session, assets::AssetSet content, Resolution resolution, std::array<game::Proportions, 2> shown)
        : session{std::move(session)}, content{std::move(content)}, resolution{resolution}, shown{shown} {}

    game::Game session;
    assets::AssetSet content;
    Resolution resolution;
    std::unique_ptr<Renderer> renderer;
    std::array<game::Proportions, 2> shown;
    std::array<bool, 2> polished{true, true};
    std::array<game::Proportions, 2> pending;
    std::chrono::steady_clock::time_point changed_at{};
    std::chrono::steady_clock::time_point shape_ready_at{};

    ui::Typography typography;
    ui::DrawList list;
    render::UiAssets interface;
    std::unique_ptr<app::App> flow;
};

retro_environment_t environment = nullptr;
retro_video_refresh_t video_refresh = nullptr;
retro_input_poll_t input_poll = nullptr;
retro_input_state_t input_state = nullptr;
retro_log_printf_t log_printf = nullptr;
retro_hw_render_callback hardware{};
std::unique_ptr<Runtime> runtime;

void log(retro_log_level level, const std::string& message) {
    if (log_printf) {
        log_printf(level, "[pingping] %s\n", message.c_str());
    } else {
        std::fprintf(stderr, "[pingping] %s\n", message.c_str());
    }
}

Resolution read_resolution() {
    retro_variable variable{"pingping_resolution", nullptr};
    unsigned width = 0;
    unsigned height = 0;
    if (environment(RETRO_ENVIRONMENT_GET_VARIABLE, &variable) && variable.value &&
        std::sscanf(variable.value, "%ux%u", &width, &height) == 2 && width > 0 && height > 0 &&
        width <= kMaxResolution.width && height <= kMaxResolution.height) {
        return {width, height};
    }
    return kDefaultResolution;
}

retro_game_geometry geometry_of(Resolution resolution) {
    retro_game_geometry geometry{};
    geometry.base_width = resolution.width;
    geometry.base_height = resolution.height;
    geometry.max_width = kMaxResolution.width;
    geometry.max_height = kMaxResolution.height;
    geometry.aspect_ratio = static_cast<float>(resolution.width) / static_cast<float>(resolution.height);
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
    if (auto ready = renderer->initialize(runtime->content); !ready) {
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

// RetroArch maps a keyboard and a remote onto the pad, so the pad is all the menus read, plus Backspace as Back (Escape is the
// frontend's own). Either pad drives a menu.
ui::Nav read_nav() {
    ui::Nav nav;
    nav.up = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_UP) || stick_past(RETRO_DEVICE_ID_ANALOG_Y, -1.0f);
    nav.down = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_DOWN) || stick_past(RETRO_DEVICE_ID_ANALOG_Y, 1.0f);
    nav.left = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_LEFT) || stick_past(RETRO_DEVICE_ID_ANALOG_X, -1.0f);
    nav.right = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_RIGHT) || stick_past(RETRO_DEVICE_ID_ANALOG_X, 1.0f);
    nav.ok = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_A) || held_on_any_port(RETRO_DEVICE_ID_JOYPAD_START);
    nav.back = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_B) || key(RETROK_BACKSPACE);
    nav.previous = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_L);
    nav.next = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_R);
    return nav;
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
    controls.nav = read_nav();
    controls.start = held_on_any_port(RETRO_DEVICE_ID_JOYPAD_START);
    controls.input = read_input();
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

void start_interface(const std::string& directory, const assets::Manifest& manifest) {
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
    if (!manifest.debug.empty() && std::find(known.begin(), known.end(), manifest.debug) == known.end()) {
        log(RETRO_LOG_WARN, "t6club-debug '" + manifest.debug + "' is not a screen, opening the title");
    }
    state.flow = std::make_unique<app::App>(state.session, app::Options{directory, manifest.debug, manifest.player2});
}

}

extern "C" {

RETRO_API void retro_set_environment(retro_environment_t callback) {
    environment = callback;

    static const retro_variable variables[] = {
        {"pingping_resolution", "Internal resolution; 1280x720|1920x1080|960x540|640x360"},
        {nullptr, nullptr},
    };
    callback(RETRO_ENVIRONMENT_SET_VARIABLES, const_cast<retro_variable*>(variables));

    retro_log_callback logging{};
    if (callback(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &logging)) log_printf = logging.log;
}

RETRO_API void retro_set_video_refresh(retro_video_refresh_t callback) { video_refresh = callback; }
RETRO_API void retro_set_audio_sample(retro_audio_sample_t) {}
RETRO_API void retro_set_audio_sample_batch(retro_audio_sample_batch_t) {}
RETRO_API void retro_set_input_poll(retro_input_poll_t callback) { input_poll = callback; }
RETRO_API void retro_set_input_state(retro_input_state_t callback) { input_state = callback; }

RETRO_API void retro_init() {}
RETRO_API void retro_deinit() {}
RETRO_API unsigned retro_api_version() { return RETRO_API_VERSION; }

RETRO_API void retro_get_system_info(retro_system_info* info) {
    *info = {};
    info->library_name = "The Tidy Tactical Table Tennis Club";
    info->library_version = "0.1";
    info->valid_extensions = "txt";
    info->need_fullpath = true;
    info->block_extract = true;
}

RETRO_API void retro_get_system_av_info(retro_system_av_info* info) {
    *info = {};
    info->geometry = geometry_of(runtime ? runtime->resolution : kDefaultResolution);
    info->timing.fps = kFramesPerSecond;
    info->timing.sample_rate = 44100.0;
}

RETRO_API void retro_set_controller_port_device(unsigned, unsigned) {}
RETRO_API void retro_reset() {}

RETRO_API bool retro_load_game(const retro_game_info* content) {
    if (!content || !content->path) {
        log(RETRO_LOG_ERROR, "content required: open pingpong.txt");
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
    auto loaded_assets = assets::load_assets(directory, *parsed, match.court());
    if (!loaded_assets) {
        log(RETRO_LOG_ERROR, loaded_assets.error().message);
        return false;
    }

    const auto loaded = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started);
    const assets::MeshData& character = (*loaded_assets)[game::ModelId::CharacterAway];
    log(RETRO_LOG_INFO, "assets loaded in " + std::to_string(loaded.count()) + " ms, character mesh " + std::to_string(character.vertices.size()) +
                            " vertices / " + std::to_string(character.indices.size() / 3) + " triangles");

    runtime = std::make_unique<Runtime>(game::Game{match, loaded_assets->skeleton}, std::move(*loaded_assets), read_resolution(),
                                        std::array<game::Proportions, 2>{parsed->roster.home.shape, parsed->roster.away.shape});
    start_interface(directory, *parsed);
    return true;
}

RETRO_API bool retro_load_game_special(unsigned, const retro_game_info*, size_t) { return false; }
RETRO_API void retro_unload_game() { runtime.reset(); }

RETRO_API void retro_run() {
    if (!runtime) return;

    bool options_changed = false;
    if (environment(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &options_changed) && options_changed) {
        runtime->resolution = read_resolution();
        retro_game_geometry geometry = geometry_of(runtime->resolution);
        environment(RETRO_ENVIRONMENT_SET_GEOMETRY, &geometry);
    }

    input_poll();
    const auto [width, height] = runtime->resolution;
    constexpr float kStep = static_cast<float>(1.0 / kFramesPerSecond);
    if (runtime->flow) {
        runtime->list.begin(runtime->typography, static_cast<int>(width), static_cast<int>(height));
        app::frame(*runtime->flow, read_controls(), kStep, runtime->list);
    } else {
        runtime->session.update(read_input(), kStep);
    }
    refresh_shapes();
    report_events();
    report_moves();

    if (!runtime->renderer) {
        video_refresh(nullptr, width, height, 0);
        return;
    }
    const render::RenderTarget target{static_cast<unsigned>(hardware.get_current_framebuffer()), static_cast<int>(width), static_cast<int>(height)};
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
