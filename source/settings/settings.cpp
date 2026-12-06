#include "t6club/settings/settings.hpp"

#include <algorithm>
#include <charconv>

namespace T6::settings {

namespace {

struct Field {
    std::string_view key;
    bool (*set)(Settings&, std::string_view);
    std::string (*get)(const Settings&);
};

template <class E>
bool assign(E& target, std::string_view text) {
    const std::optional<E> value = named<E>(text);
    if (value) target = *value;
    return value.has_value();
}

// What the shadow setting was called before it was Off, Low, High.
constexpr std::array<std::array<std::string_view, 2>, 2> kFormerShadows{{{"blob", "low"}, {"projected", "high"}}};

std::string_view current_shadow_name(std::string_view text) {
    for (const auto& [former, current] : kFormerShadows) {
        if (text == former) return current;
    }
    return text;
}

template <class E>
std::string text_of(E value) { return std::string{name_of(value)}; }

bool assign_volume(std::uint8_t& target, std::string_view text) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size()) return false;
    target = static_cast<std::uint8_t>(std::clamp(value, 0, kMaxVolume));
    return true;
}

template <Channel C>
constexpr Field volume_field(std::string_view key) {
    constexpr auto at = static_cast<std::size_t>(C);
    return {key, [](Settings& s, std::string_view v) { return assign_volume(s.volume[at], v); },
            [](const Settings& s) { return std::to_string(static_cast<int>(s.volume[at])); }};
}

constexpr std::array<Field, 13> kFields{{
    {"shadows", [](Settings& s, std::string_view v) { return assign(s.shadows, current_shadow_name(v)); }, [](const Settings& s) { return text_of(s.shadows); }},
    {"models", [](Settings& s, std::string_view v) { return assign(s.models, v); }, [](const Settings& s) { return text_of(s.models); }},
    {"textures", [](Settings& s, std::string_view v) { return assign(s.textures, v); }, [](const Settings& s) { return text_of(s.textures); }},
    {"bounce", [](Settings& s, std::string_view v) { return assign(s.bounce, v); }, [](const Settings& s) { return text_of(s.bounce); }},
    {"stroke_names", [](Settings& s, std::string_view v) { return assign(s.stroke_names, v); }, [](const Settings& s) { return text_of(s.stroke_names); }},
    {"match_style", [](Settings& s, std::string_view v) { return assign(s.match_style, v); }, [](const Settings& s) { return text_of(s.match_style); }},
    {"best_of", [](Settings& s, std::string_view v) { return assign(s.best_of, v); }, [](const Settings& s) { return text_of(s.best_of); }},
    {"language", [](Settings& s, std::string_view v) {
         if (!v.empty()) s.language = std::string{v};
         return !v.empty();
     }, [](const Settings& s) { return s.language; }},
    {"music", [](Settings& s, std::string_view v) { return assign(s.music, v); }, [](const Settings& s) { return text_of(s.music); }},
    volume_field<Channel::Master>("volume_master"),
    volume_field<Channel::Music>("volume_music"),
    volume_field<Channel::Effects>("volume_effects"),
    volume_field<Channel::Shoes>("volume_shoes"),
}};

std::string_view trimmed(std::string_view text) {
    constexpr std::string_view kBlank = " \t\r";
    const std::size_t first = text.find_first_not_of(kBlank);
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of(kBlank) - first + 1);
}

}

std::string to_text(const Settings& settings) {
    std::string text;
    for (const Field& field : kFields) {
        text += field.key;
        text += '=';
        text += field.get(settings);
        text += '\n';
    }
    return text;
}

Settings parse(std::string_view text) {
    Settings settings;
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        const std::string_view line = trimmed(text.substr(0, end));
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);

        const std::size_t equals = line.find('=');
        if (line.empty() || line.front() == '#' || equals == std::string_view::npos) continue;
        const std::string_view key = trimmed(line.substr(0, equals));
        for (const Field& field : kFields) {
            if (field.key == key) field.set(settings, trimmed(line.substr(equals + 1)));
        }
    }
    return settings;
}

}
