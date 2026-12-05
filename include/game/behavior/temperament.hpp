#pragma once

#include <array>

namespace pingping::game {

// What a player is like right now, each 0..1: how hard they go for the point, how close they stand to the table, how tired they are.
struct Factors {
    float aggression = 0.5f;
    float closeness = 0.5f;
    float fatigue = 0.0f;
};

// How that shows: every field is a plain number the rest of the game reads, filled in by the rule table below.
struct Style {
    float stance = 0.0f;
    float hop_chance = 0.0f;
    float hop_height = 0.0f;
    float advance = 0.0f;
    float crouch = 0.0f;
    float meet_shift = 0.0f;
    float power = 0.0f;
    float spin = 0.0f;
};

// A rule sets one field as a base plus a weight per factor and one for aggression and closeness together (an aggressive player
// who is also close opens the stance far more than either alone). The table is the whole policy: tuning a character means editing
// numbers, not branching.
struct Rule {
    float Style::* field;
    float base;
    float aggression;
    float closeness;
    float together;
    float fatigue;
};

inline constexpr std::array kRules{
    Rule{&Style::stance, -0.040f, 0.020f, 0.050f, 0.090f, -0.015f},
    Rule{&Style::hop_chance, 0.25f, 0.55f, 0.00f, 0.15f, -0.30f},
    Rule{&Style::hop_height, 0.70f, 0.70f, 0.00f, 0.00f, -0.50f},
    Rule{&Style::advance, 0.00f, 0.30f, 0.00f, 0.00f, -0.15f},
    Rule{&Style::crouch, 0.00f, 0.040f, 0.00f, 0.020f, 0.030f},
    Rule{&Style::meet_shift, 0.15f, -0.50f, 0.00f, 0.00f, 0.15f},
    Rule{&Style::power, 0.00f, 1.00f, 0.00f, 0.00f, -0.30f},
    Rule{&Style::spin, 0.85f, 0.35f, 0.00f, 0.00f, -0.20f},
};

constexpr Style style_for(const Factors& factors) {
    Style style;
    for (const Rule& rule : kRules) {
        style.*rule.field = rule.base + rule.aggression * factors.aggression + rule.closeness * factors.closeness +
                            rule.together * factors.aggression * factors.closeness + rule.fatigue * factors.fatigue;
    }
    return style;
}

}
