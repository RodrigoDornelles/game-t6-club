#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace T6::settings {

// Off draws nothing. Low bakes ambient occlusion into the characters and puts one soft blob under each foot and the ball; High keeps the
// occlusion and replaces the blobs with shadows projected onto the floor and the table.
enum class Shadows : std::uint8_t { Off, Low, High };
enum class Quality : std::uint8_t { Low, Medium, High };
enum class Bounce : std::uint8_t { Off, On };
// Whether the name of a stroke rises over the player each time one is played.
// How a match is played: Realtime is the game as it is; Turn (to come) slows time and lets the player choose each stroke.
enum class MatchStyle : std::uint8_t { Realtime, Turn, Hardcore };
enum class StrokeNames : std::uint8_t { Off, On };
enum class BestOf : std::uint8_t { Three, Five, Infinite };
enum class Music : std::uint8_t { Classic, Rock };
// The four volume sliders of the Audio tab (the sound itself is not in the game yet).
enum class Channel : std::uint8_t { Master, Music, Effects, Shoes };
inline constexpr std::size_t kChannelCount = 4;
inline constexpr int kMaxVolume = 100;

struct Settings {
    Shadows shadows = Shadows::Low;
    Quality models = Quality::High;
    Quality textures = Quality::High;
    // Soft tissue and skirt physics. Off skips the springs and leaves the soft joints without weight, so the characters are rigid but cheaper.
    Bounce bounce = Bounce::On;
    StrokeNames stroke_names = StrokeNames::Off;
    MatchStyle match_style = MatchStyle::Realtime;
    BestOf best_of = BestOf::Three;
    // The code of a language in assets/i18n (en-US, pt-BR); one the game does not have falls back to English.
    std::string language = "en-US";
    Music music = Music::Classic;
    // 0 to kMaxVolume, indexed by Channel.
    std::array<std::uint8_t, kChannelCount> volume{100, 100, 100, 100};

    // The best-of the score is made with: 3, 5, or 0 for a match that never ends.
    constexpr unsigned games() const { return best_of == BestOf::Five ? 5u : best_of == BestOf::Infinite ? 0u : 3u; }

    bool operator==(const Settings&) const = default;
};

namespace detail {

template <class E>
struct Table;

template <>
struct Table<Shadows> {
    static constexpr std::array<Shadows, 3> values{Shadows::Off, Shadows::Low, Shadows::High};
    static constexpr std::array<std::string_view, 3> names{"off", "low", "high"};
};

template <>
struct Table<Quality> {
    static constexpr std::array<Quality, 3> values{Quality::Low, Quality::Medium, Quality::High};
    static constexpr std::array<std::string_view, 3> names{"low", "medium", "high"};
};

template <>
struct Table<Bounce> {
    static constexpr std::array<Bounce, 2> values{Bounce::Off, Bounce::On};
    static constexpr std::array<std::string_view, 2> names{"off", "on"};
};

template <>
struct Table<MatchStyle> {
    static constexpr std::array<MatchStyle, 3> values{MatchStyle::Realtime, MatchStyle::Turn, MatchStyle::Hardcore};
    static constexpr std::array<std::string_view, 3> names{"realtime", "turn", "hardcore"};
};

template <>
struct Table<StrokeNames> {
    static constexpr std::array<StrokeNames, 2> values{StrokeNames::Off, StrokeNames::On};
    static constexpr std::array<std::string_view, 2> names{"off", "on"};
};

template <>
struct Table<BestOf> {
    static constexpr std::array<BestOf, 3> values{BestOf::Three, BestOf::Five, BestOf::Infinite};
    static constexpr std::array<std::string_view, 3> names{"3", "5", "infinite"};
};

template <>
struct Table<Music> {
    static constexpr std::array<Music, 2> values{Music::Classic, Music::Rock};
    static constexpr std::array<std::string_view, 2> names{"classic", "rock"};
};

template <class E>
concept Option = requires { Table<E>::values; };

template <Option E>
constexpr E stepped(E value, int direction) {
    constexpr int count = static_cast<int>(Table<E>::values.size());
    return Table<E>::values[static_cast<std::size_t>((static_cast<int>(value) + count + direction) % count)];
}

}

// Lowercase, as written in the settings text.
template <detail::Option E>
constexpr std::string_view name_of(E value) { return detail::Table<E>::names[static_cast<std::size_t>(value)]; }

template <detail::Option E>
constexpr std::optional<E> named(std::string_view name) {
    for (std::size_t i = 0; i < detail::Table<E>::names.size(); ++i) {
        if (detail::Table<E>::names[i] == name) return detail::Table<E>::values[i];
    }
    return std::nullopt;
}

// Both wrap around, so a menu row can cycle with left and right.
template <detail::Option E>
constexpr E next(E value) { return detail::stepped(value, 1); }

template <detail::Option E>
constexpr E previous(E value) { return detail::stepped(value, -1); }

// One "key=value" line per field.
std::string to_text(const Settings& settings);

// Lines that are blank, comments (#), unknown keys or unknown values leave the default of that field.
Settings parse(std::string_view text);

}
