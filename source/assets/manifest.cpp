#include "t6club/assets/manifest.hpp"

#include "t6club/assets/toml.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdlib>
#include <initializer_list>
#include <map>
#include <optional>
#include <string>

namespace T6::assets {

namespace {

// strtof, because the float overload of from_chars is missing from the wasm toolchain's standard library.
std::optional<float> parse_float(std::string_view text) {
    const std::string copy{text};
    char* end = nullptr;
    const float value = std::strtof(copy.c_str(), &end);
    if (copy.empty() || end != copy.c_str() + copy.size()) return std::nullopt;
    return value;
}

std::optional<unsigned> parse_side(std::string_view text) {
    unsigned value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size()) return std::nullopt;
    return value;
}

// "1280x720": both sides within kMinSide..kMaxSide.
std::optional<Resolution> parse_resolution(std::string_view text) {
    const std::size_t cross = text.find_first_of("xX");
    if (cross == std::string_view::npos) return std::nullopt;
    const auto width = parse_side(text.substr(0, cross));
    const auto height = parse_side(text.substr(cross + 1));
    if (!width || !height || *width < kMinSide || *width > kMaxSide || *height < kMinSide || *height > kMaxSide) return std::nullopt;
    return Resolution{*width, *height};
}

// A key of the manifest itself (not a player's): the name after kKeyPrefix and what it does with its value.
struct Setting {
    std::string_view name;
    std::string_view expects;
    bool (*apply)(Manifest&, std::string_view value);
};

constexpr std::array<Setting, 4> kSettings{{
    {"player2", "true or false", [](Manifest& manifest, std::string_view value) {
         if (value != "true" && value != "false" && value != "enabled" && value != "disabled") return false;
         manifest.player2 = value == "true" || value == "enabled";
         return true;
     }},
    {"multiplayer", "true or false", [](Manifest& manifest, std::string_view value) {
         if (value != "true" && value != "false" && value != "enabled" && value != "disabled") return false;
         manifest.multiplayer = value == "true" || value == "enabled";
         return true;
     }},
    {"resolution", "WxH with each side 320 to 1920, like 1280x720", [](Manifest& manifest, std::string_view value) {
         const auto size = parse_resolution(value);
         if (size) manifest.resolution = size;
         return size.has_value();
     }},
    {"orientation", "auto, portrait, landscape, flip, portrait-flip or landscape-flip", [](Manifest& manifest, std::string_view value) {
         const auto found = parse_orientation(value);
         if (found) manifest.orientation = found;
         return found.has_value();
     }},
}};

constexpr std::string_view kFile = "t6club.toml";

// The names the content file calls a trait by, as `siluete` and `glueto` were typed; "height" is known but nothing uses it yet.
struct TraitName {
    std::string_view name;
    std::optional<game::Trait> trait;
};
constexpr std::array<TraitName, 10> kTraitNames{{{"silhouette", game::Trait::Silhouette}, {"siluete", game::Trait::Silhouette}, {"bust", game::Trait::Bust},
                                                  {"glutes", game::Trait::Glutes}, {"gluteos", game::Trait::Glutes}, {"glueto", game::Trait::Glutes},
                                                  {"arms", game::Trait::Arms}, {"arm", game::Trait::Arms}, {"legs", game::Trait::Legs}, {"height", std::nullopt}}};

const TraitName* trait_name(std::string_view name) {
    const auto found = std::find_if(kTraitNames.begin(), kTraitNames.end(), [&](const TraitName& entry) { return entry.name == name; });
    return found == kTraitNames.end() ? nullptr : &*found;
}

std::string unknown_key(const TomlEntry& entry) { return std::string{kFile} + ": unknown key '" + entry.key + "' in [" + entry.table + "] ignored"; }

std::string invalid_value(const TomlEntry& entry) { return std::string{kFile} + ": '" + entry.key + "' has invalid value '" + entry.value + "'"; }

bool is_table(const TomlEntry& entry, std::string_view prefix) { return entry.table.starts_with(prefix); }

// "person#1" -> 1, the order the people are written in: the first plays at home, the second away.
std::optional<std::size_t> person_index(const TomlEntry& entry) {
    if (!is_table(entry, "person#")) return std::nullopt;
    const auto index = parse_side(std::string_view{entry.table}.substr(7));
    if (!index || *index > 1) return std::nullopt;
    return static_cast<std::size_t>(*index);
}

base::Result<void> apply_option(Manifest& manifest, const TomlEntry& entry) {
    if (!entry.key.starts_with(kKeyPrefix)) {
        manifest.warnings.push_back(unknown_key(entry));
        return {};
    }
    const std::string_view name = std::string_view{entry.key}.substr(kKeyPrefix.size());
    const auto known = std::find_if(kSettings.begin(), kSettings.end(), [&](const Setting& setting) { return setting.name == name; });
    if (known == kSettings.end()) {
        manifest.warnings.push_back(unknown_key(entry));
        return {};
    }
    if (!known->apply(manifest, entry.value)) return base::fail(invalid_value(entry) + ", expected " + std::string{known->expects});
    return {};
}

// [debug] entrypoint="title": opens straight on a screen while developing.
void apply_debug(Manifest& manifest, const TomlEntry& entry) {
    if (entry.key == "entrypoint") manifest.debug = entry.value;
    else manifest.warnings.push_back(unknown_key(entry));
}

base::Result<void> apply_person(Manifest& manifest, std::size_t index, const TomlEntry& entry) {
    game::Appearance& look = index == 0 ? manifest.roster.home : manifest.roster.away;
    std::string_view field = entry.key;
    if (field.starts_with("body-") || field.starts_with("body.")) field.remove_prefix(5);

    if (field == "name") {
        manifest.names[index] = entry.value;
    } else if (field == "gender") {
        // Settled before the rest, in apply_people.
    } else if (field == "skin") {
        const auto skin = game::skin_named(entry.value);
        if (!skin) return base::fail(invalid_value(entry));
        look.skin = *skin;
    } else if (entry.key == "outfit.pants") {
        if (entry.value != "skirt" && entry.value != "shorts") return base::fail(invalid_value(entry) + ", expected skirt or shorts");
        look.skirt = entry.value == "skirt";
    } else if (const TraitName* trait = trait_name(field); trait && entry.key.starts_with("body")) {
        const auto amount = parse_float(entry.value);
        if (!amount) return base::fail(invalid_value(entry));
        if (trait->trait) game::value_of(look.shape, *trait->trait) = *amount;
    } else {
        manifest.warnings.push_back(unknown_key(entry));
    }
    return {};
}

// [limits.female] and [limits.male]: body-<trait>-min and -max. A range counts only when both ends are written.
base::Result<void> apply_limit(Manifest& manifest, std::map<std::string, std::array<std::optional<float>, 2>>& ends, const TomlEntry& entry) {
    std::string_view field = entry.key;
    if (field == "gender") return {};
    const bool low = field.ends_with("-min");
    const bool high = field.ends_with("-max");
    if ((low || high) && field.starts_with("body-")) {
        const TraitName* trait = trait_name(field.substr(5, field.size() - 9));
        if (trait) {
            const auto amount = parse_float(entry.value);
            if (!amount) return base::fail(invalid_value(entry));
            if (trait->trait) ends[entry.table + "/" + std::string{game::name_of(*trait->trait)}][high ? 1 : 0] = *amount;
            return {};
        }
    }
    manifest.warnings.push_back(unknown_key(entry));
    return {};
}

// [limits.sfx]: squeak-friction-min and squeak-friction-full, both above zero.
base::Result<void> apply_sound_limit(Manifest& manifest, const TomlEntry& entry) {
    float* target = entry.key == "squeak-friction-min" ? &manifest.sound.squeak_min : entry.key == "squeak-friction-full" ? &manifest.sound.squeak_full : nullptr;
    if (!target) {
        manifest.warnings.push_back(unknown_key(entry));
        return {};
    }
    const auto amount = parse_float(entry.value);
    if (!amount || *amount <= 0.0f) return base::fail(invalid_value(entry) + ", expected a number above 0");
    *target = *amount;
    return {};
}

}

std::optional<Orientation> parse_orientation(std::string_view text) {
    if (text == "auto") return Orientation::Auto;
    if (text == "portrait") return Orientation::Portrait;
    if (text == "landscape") return Orientation::Landscape;
    if (text == "flip") return Orientation::Flip;
    if (text == "portrait-flip") return Orientation::PortraitFlipped;
    if (text == "landscape-flip") return Orientation::LandscapeFlipped;
    return std::nullopt;
}

base::Result<Manifest> parse_manifest(std::string_view text) {
    Manifest manifest;
    const std::vector<TomlEntry> entries = parse_toml(text);
    std::map<std::string, std::array<std::optional<float>, 2>> ends;

    // A person's gender picks their body's skin before `skin` may change it, whatever the order of the lines.
    for (const TomlEntry& entry : entries) {
        const auto index = person_index(entry);
        if (!index || entry.key != "gender") continue;
        const auto body = entry.value == "female" ? std::optional{game::Body::Feminine} : entry.value == "male" ? std::optional{game::Body::Masculine} : std::nullopt;
        if (!body) return base::fail(invalid_value(entry) + ", expected female or male");
        (*index == 0 ? manifest.roster.home : manifest.roster.away).skin = game::skin_for(*body);
    }
    for (const TomlEntry& entry : entries) {
        base::Result<void> applied;
        if (entry.table == "core.options") applied = apply_option(manifest, entry);
        else if (entry.table == "debug") apply_debug(manifest, entry);
        else if (const auto index = person_index(entry)) applied = apply_person(manifest, *index, entry);
        else if (entry.table == "limits.female" || entry.table == "limits.male") applied = apply_limit(manifest, ends, entry);
        else if (entry.table == "limits.sfx") applied = apply_sound_limit(manifest, entry);
        else manifest.warnings.push_back(unknown_key(entry));
        if (!applied) return std::unexpected{std::move(applied.error())};
    }
    if (manifest.sound.squeak_full <= manifest.sound.squeak_min) manifest.sound.squeak_full = manifest.sound.squeak_min * 2.0f;

    for (game::Body body : game::kBodies) {
        const std::string table = body == game::Body::Feminine ? "limits.female" : "limits.male";
        for (game::Trait trait : game::kTraits) {
            const auto found = ends.find(table + "/" + std::string{game::name_of(trait)});
            if (found == ends.end() || !found->second[0] || !found->second[1] || *found->second[0] > *found->second[1]) continue;
            manifest.roster.limits.of(body, trait) = {*found->second[0], *found->second[1], true};
        }
    }
    return manifest;
}

}
