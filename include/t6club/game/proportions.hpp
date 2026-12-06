#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string_view>

#include "t6club/game/body.hpp"

namespace T6::game {

// Every trait is an offset from the authored mesh: 0 is exactly the mesh, positive grows the feminine side of it and negative the masculine
// one. The bust becomes a pectoral, the glutes the whole leg, the silhouette a broad-shouldered frame and the arms a heavier build; legs go thinner below 0
// and thicker above.
inline float growth(float trait) { return std::max(trait, 0.0f); }
inline float reversal(float trait) { return std::max(-trait, 0.0f); }

// How the traits turn into actual growth, read by the body shaper, the level of subdivision and what is worn over the body.
// The bust grows quickly at first and then turns into roundness: the first steps are all projection, past about 0.6 the growth is
// steeper, and the depth saturates while the footprint widens and lifts (the shaper reads the excess), so a big one is a round shape and
// not a longer cone. The ribcage stays as wide as it was: a bust adds depth, not width.
inline float bust_fullness(float bust) {
    const float amount = growth(bust);
    return amount < 0.6f ? amount : 0.6f + (amount - 0.6f) * 1.75f;
}
inline float bust_excess(float bust) { return std::max(bust_fullness(bust) - 0.8f, 0.0f); }
inline float bust_projection(float bust) {
    const float fullness = bust_fullness(bust);
    return fullness < 0.9f ? fullness : 0.9f + 0.2f * (1.0f - std::exp(-3.0f * (fullness - 0.9f)));
}
inline float bust_radius(float bust) { return 0.040f + 0.013f * std::log1p(0.8f * growth(bust)); }

// The seat follows a logarithm like the bust, so every step still shows but costs more than the last. Past about 0.7 the growth also goes
// to the hips and the thighs, down to the calf: a smooth maximum (no corner) under a logarithm, zero at the flat 1.0.
inline float thigh_bulk(float glutes) {
    auto fullness = [](float trait) {
        const float beyond = trait - 0.7f;
        return std::log1p(0.5f * (beyond + std::hypot(beyond, 0.4f)));
    };
    return std::max(fullness(glutes) - fullness(0.0f), 0.0f);
}
inline float cheek_depth(float glutes) { return 0.035f * std::log1p(4.0f * growth(glutes)); }
inline float cheek_radius(float glutes) { return 0.075f + 0.015f * std::log1p(growth(glutes)); }
// The masculine side of the seat: no cheek, the whole leg fills out instead, evenly from hip to ankle.
inline float leg_fill(float glutes) { return 0.9f * (1.0f - std::exp(-reversal(glutes) / 1.2f)); }
// The masculine side of the bust: a pectoral, wide and flat, standing out ever more slowly.
inline float pectoral_depth(float bust) { return 0.022f * (1.0f - std::exp(-reversal(bust) / 0.8f)); }
// Where the thighs are heavy the waist reads less pinched.
inline float waist_ease(float glutes) {
    const float bulk = thigh_bulk(glutes);
    return 1.0f / (1.0f + 0.9f * bulk * bulk);
}

// The silhouette is the whole frame at once: shoulders closer together, a slimmer waist and wider hips as it grows; the other way
// round, but milder, as it shrinks. Every step narrows less than the last, toward a limit (a hyperbola, which keeps responding at large
// values longer than an exponential would): a waist cannot vanish.
inline float hip_flare(float silhouette) {
    return silhouette < 0.0f ? -0.6f * (1.0f - std::exp(silhouette / 1.2f)) : 1.15f * (1.0f - std::exp(-silhouette / 0.75f));
}
inline float saturate(float amount, float limit, float knee) { return limit * amount / (amount + knee); }
inline float waist_pinch(float silhouette) { return silhouette < 0.0f ? -hip_flare(silhouette) : -saturate(silhouette, 1.0f, 0.5f); }
inline float shoulder_narrowing(float silhouette) { return silhouette < 0.0f ? 0.22f * hip_flare(silhouette) : -0.15f * waist_pinch(silhouette); }
// The arms have their own trait: they slim down up to a limit and grow heavier the other way.
inline float arm_girth(float arms) { return arms < 0.0f ? 1.4f * (1.0f - std::exp(arms / 1.2f)) : -saturate(arms, 1.2f, 0.6f); }

// How much the frame and the thighs widen the body, shared by the body shaper and by what is worn over it.
inline constexpr float kHipsWidthGain = 0.28f;
inline constexpr float kLegGirthGain = 0.30f;
inline constexpr float kThighBulkGain = 0.42f;
// What is worn over the body follows it: how wide the hips are (the frame, then the upper thighs), how far the seat reaches behind the
// back (the cheeks plus what the thighs push back, in units of a medium one) and how much the thighs have grown.
inline float hip_span(float silhouette, float glutes) { return (1.0f + kHipsWidthGain * hip_flare(silhouette)) * (1.0f + 0.12f * thigh_bulk(glutes)); }
inline float cheek_projection(float glutes) { return (cheek_depth(glutes) + 0.012f * thigh_bulk(glutes)) / 0.075f; }
inline float thigh_growth(float legs, float glutes) { return kLegGirthGain * (legs + leg_fill(glutes)) + kThighBulkGain * thigh_bulk(glutes); }

struct Proportions {
    float silhouette = 0.0f;
    float bust = 0.0f;
    float glutes = 0.0f;
    float legs = 0.0f;
    float arms = 0.0f;

    friend constexpr bool operator==(const Proportions&, const Proportions&) = default;
};

enum class Trait : std::uint8_t { Silhouette, Bust, Glutes, Legs, Arms };

inline constexpr std::array<Trait, 5> kTraits{Trait::Silhouette, Trait::Bust, Trait::Glutes, Trait::Legs, Trait::Arms};

constexpr Trait next(Trait trait) { return kTraits[(static_cast<std::size_t>(trait) + 1) % kTraits.size()]; }

constexpr std::string_view name_of(Trait trait) {
    constexpr std::array<std::string_view, 5> names{"silhouette", "bust", "glutes", "legs", "arms"};
    return names[static_cast<std::size_t>(trait)];
}

constexpr std::optional<Trait> trait_named(std::string_view name) {
    for (Trait trait : kTraits) {
        if (name_of(trait) == name) return trait;
    }
    return std::nullopt;
}

constexpr float Proportions::* member_of(Trait trait) {
    constexpr std::array<float Proportions::*, 5> members{&Proportions::silhouette, &Proportions::bust, &Proportions::glutes, &Proportions::legs, &Proportions::arms};
    return members[static_cast<std::size_t>(trait)];
}

constexpr float& value_of(Proportions& shape, Trait trait) { return shape.*member_of(trait); }
constexpr float value_of(const Proportions& shape, Trait trait) { return shape.*member_of(trait); }

// Starting point for a character; every trait can be overridden afterwards.
constexpr Proportions preset(Body body) {
    return body == Body::Feminine ? Proportions{1.0f, 0.35f, 0.15f, 0.5f, 0.6f} : Proportions{};
}

}
