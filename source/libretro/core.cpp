#include <array>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>

#include <libretro.h>

#include "game/game.hpp"
#include "assets/files.hpp"
#include "assets/manifest.hpp"
#include "assets/asset_set.hpp"
#include "render/renderer.hpp"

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

struct Runtime {
    game::Game session;
    assets::AssetSet content;
    Resolution resolution;
    std::unique_ptr<Renderer> renderer;
    std::array<game::Proportions, 2> shown;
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

bool held(unsigned button) { return input_state(0, RETRO_DEVICE_JOYPAD, 0, button) != 0; }

bool key(unsigned code) { return input_state(0, RETRO_DEVICE_KEYBOARD, 0, code) != 0; }

float stick(unsigned index, unsigned axis) {
    const float value = static_cast<float>(input_state(0, RETRO_DEVICE_ANALOG, index, axis)) / 32767.0f;
    return value > -kStickDeadZone && value < kStickDeadZone ? 0.0f : value;
}

float axis_of(bool negative, bool positive, float analog) {
    return base::clamp(static_cast<float>(positive) - static_cast<float>(negative) + analog, -1.0f, 1.0f);
}

game::Input read_input() {
    game::Input input;
    input.dpad_left = held(RETRO_DEVICE_ID_JOYPAD_LEFT);
    input.dpad_right = held(RETRO_DEVICE_ID_JOYPAD_RIGHT);
    input.dpad_up = held(RETRO_DEVICE_ID_JOYPAD_UP);
    input.dpad_down = held(RETRO_DEVICE_ID_JOYPAD_DOWN);
    input.orbit = axis_of(false, false, stick(RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X));
    input.tilt = axis_of(false, false, -stick(RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y));
    input.move_x = axis_of(false, false, stick(RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X));
    input.move_y = axis_of(false, false, -stick(RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y));
    input.zoom = axis_of(held(RETRO_DEVICE_ID_JOYPAD_L2) || key(RETROK_PAGEUP), held(RETRO_DEVICE_ID_JOYPAD_R2) || key(RETROK_PAGEDOWN), 0.0f);
    input.attack = held(RETRO_DEVICE_ID_JOYPAD_A);
    input.strong = held(RETRO_DEVICE_ID_JOYPAD_B);
    input.light = held(RETRO_DEVICE_ID_JOYPAD_X);
    input.block = held(RETRO_DEVICE_ID_JOYPAD_Y);
    input.jump = held(RETRO_DEVICE_ID_JOYPAD_L);
    input.malice = held(RETRO_DEVICE_ID_JOYPAD_R);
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
    input.toggle_human = held(RETRO_DEVICE_ID_JOYPAD_START);
    input.aggression_up = key(RETROK_v) || held(RETRO_DEVICE_ID_JOYPAD_R3);
    input.aggression_down = key(RETROK_c) || held(RETRO_DEVICE_ID_JOYPAD_L3);
    return input;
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

void report_aggression() {
    static std::array<float, 2> reported{-1.0f, -1.0f};
    const game::Rally& rally = runtime->session.rally();
    for (game::Side side : game::kSides) {
        const std::size_t i = game::index_of(side);
        if (!rally.pinned(side) || rally.aggression(side) == reported[i]) continue;
        reported[i] = rally.aggression(side);
        log(RETRO_LOG_INFO, std::string{side == game::Side::Home ? "home" : "away"} + ".aggression=" + std::to_string(reported[i]));
    }
}

void show(const std::string& text) {
    retro_message_ext message{};
    message.msg = text.c_str();
    message.duration = 4000;
    message.priority = 3;
    message.level = RETRO_LOG_INFO;
    message.target = RETRO_MESSAGE_TARGET_OSD;
    message.type = RETRO_MESSAGE_TYPE_STATUS;
    message.progress = -1;
    if (environment(RETRO_ENVIRONMENT_SET_MESSAGE_EXT, &message)) return;

    const retro_message legacy{text.c_str(), 240};
    environment(RETRO_ENVIRONMENT_SET_MESSAGE, const_cast<retro_message*>(&legacy));
}

std::string numbers_of(const game::Proportions& shape) {
    char line[128];
    std::snprintf(line, sizeof line, "silhouette %.2f  arms %.2f  bust %.2f  glutes %.2f  legs %.2f", shape.silhouette, shape.arms, shape.bust, shape.glutes, shape.legs);
    return line;
}

void report_fitting() {
    static bool was_fitting = false;
    static game::Proportions shown;
    static game::Side shown_side = game::Side::Home;
    const game::Game& session = runtime->session;
    const game::Side side = session.tuning().side;
    const game::Proportions& shape = session.match().player(side).appearance.shape;
    const char* who = side == game::Side::Home ? "home" : "away";

    if (session.fitting() && (!was_fitting || shown_side != side || !(shown == shape))) show(std::string{who} + "  " + numbers_of(shape));
    if (was_fitting && !session.fitting()) {
        for (game::Trait trait : game::kTraits) log(RETRO_LOG_INFO, std::string{who} + "." + std::string{game::name_of(trait)} + "=" + std::to_string(game::value_of(shape, trait)));
    }
    was_fitting = session.fitting();
    shown = shape;
    shown_side = side;
}

void refresh_shapes() {
    Runtime& state = *runtime;
    for (game::Side side : game::kSides) {
        const game::Proportions& wanted = state.session.match().player(side).appearance.shape;
        game::Proportions& shown = state.shown[game::index_of(side)];
        if (wanted == shown) continue;

        shown = wanted;
        if (auto shaped = assets::shape_character(state.content, side, wanted); !shaped) {
            log(RETRO_LOG_ERROR, shaped.error().message);
            continue;
        }
        if (state.renderer) state.renderer->update_mesh(game::character_model(side), state.content[game::character_model(side)]);

        const game::Tuning tuning = state.session.tuning();
        if (tuning.side == side) {
            log(RETRO_LOG_INFO, std::string{side == game::Side::Home ? "home." : "away."} + std::string{game::name_of(tuning.trait)} + "=" +
                                    std::to_string(game::value_of(wanted, tuning.trait)));
        }
    }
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
    info->library_name = "PingPing";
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

    runtime.reset(new Runtime{game::Game{match, loaded_assets->skeleton}, std::move(*loaded_assets), read_resolution(), nullptr, {parsed->roster.home.shape, parsed->roster.away.shape}});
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
    runtime->session.update(read_input(), static_cast<float>(1.0 / kFramesPerSecond));
    refresh_shapes();
    report_fitting();
    report_events();
    report_moves();
    report_aggression();

    const auto [width, height] = runtime->resolution;
    if (!runtime->renderer) {
        video_refresh(nullptr, width, height, 0);
        return;
    }
    runtime->renderer->draw(runtime->session.scene(), {static_cast<unsigned>(hardware.get_current_framebuffer()), static_cast<int>(width), static_cast<int>(height)});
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
