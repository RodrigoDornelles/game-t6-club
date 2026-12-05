#include "assets/manifest.hpp"

#include <charconv>
#include <initializer_list>
#include <optional>
#include <string>

namespace pingping::assets {

namespace {

std::string_view trim(std::string_view text) {
    constexpr std::string_view kBlank = " \t\r";
    const std::size_t begin = text.find_first_not_of(kBlank);
    if (begin == std::string_view::npos) return {};
    return text.substr(begin, text.find_last_not_of(kBlank) - begin + 1);
}

// from_chars, unlike strtof, ignores the locale a frontend may have set.
std::optional<float> parse_float(std::string_view text) {
    float value = 0.0f;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size()) return std::nullopt;
    return value;
}

enum class Pass { Presets, Overrides };

constexpr std::string_view kDebugKey = "t6club-debug";
constexpr std::string_view kPlayer2Key = "tc6-player2";

game::Appearance* appearance_named(game::Roster& roster, std::string_view side) {
    if (side == "home") return &roster.home;
    if (side == "away") return &roster.away;
    return nullptr;
}

// A preset replaces the whole shape, so it must land before any single trait that tunes it, whatever the line order.
base::Result<void> apply(Manifest& manifest, Pass pass, std::string_view key, std::string_view value) {
    const auto invalid = [&] { return "pingpong.txt: '" + std::string{key} + "' has invalid value '" + std::string{value} + "'"; };

    if (key == kDebugKey || key == kPlayer2Key) {
        if (pass != Pass::Overrides) return {};
        if (key == kDebugKey) {
            manifest.debug = std::string{value};
            return {};
        }
        if (value != "enabled" && value != "disabled") return base::fail(invalid());
        manifest.player2 = value == "enabled";
        return {};
    }

    const std::size_t dot = key.find('.');
    game::Appearance* appearance = appearance_named(manifest.roster, key.substr(0, dot));
    if (!appearance) return {};

    if (dot == std::string_view::npos) {
        if (pass != Pass::Presets) return {};
        const auto body = game::body_named(value);
        if (!body) return base::fail(invalid());
        appearance->shape = game::preset(*body);
        appearance->skirt = *body == game::Body::Feminine;
        return {};
    }
    if (pass != Pass::Overrides) return {};

    const std::string_view field = key.substr(dot + 1);
    if (field == "skin") {
        const auto skin = game::skin_named(value);
        if (!skin) return base::fail(invalid());
        appearance->skin = *skin;
        return {};
    }

    if (field == "skirt") {
        if (value != "on" && value != "off") return base::fail(invalid());
        appearance->skirt = value == "on";
        return {};
    }

    const auto trait = game::trait_named(field);
    if (!trait) return {};
    const auto amount = parse_float(value);
    if (!amount) return base::fail(invalid());
    game::value_of(appearance->shape, *trait) = *amount;
    return {};
}

}

base::Result<Manifest> parse_manifest(std::string_view text) {
    Manifest manifest;

    for (Pass pass : {Pass::Presets, Pass::Overrides}) {
        std::string_view rest = text;
        while (!rest.empty()) {
            const std::size_t eol = rest.find('\n');
            const std::string_view line = trim(rest.substr(0, eol));
            rest = eol == std::string_view::npos ? std::string_view{} : rest.substr(eol + 1);

            const std::size_t equals = line.find('=');
            if (line.empty() || line.front() == '#' || equals == std::string_view::npos) continue;

            if (auto applied = apply(manifest, pass, trim(line.substr(0, equals)), trim(line.substr(equals + 1))); !applied) {
                return std::unexpected{std::move(applied.error())};
            }
        }
    }
    return manifest;
}

}
