#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace pingping::game {

enum class Body : std::uint8_t { Masculine, Feminine };

inline constexpr std::array<Body, 2> kBodies{Body::Masculine, Body::Feminine};

inline constexpr float kStandingHeight = 1.75f;

constexpr std::string_view name_of(Body body) { return body == Body::Masculine ? "masculine" : "feminine"; }

constexpr std::optional<Body> body_named(std::string_view name) {
    for (Body body : kBodies) {
        if (name_of(body) == name) return body;
    }
    return std::nullopt;
}

}
