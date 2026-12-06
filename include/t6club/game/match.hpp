#pragma once

#include <array>

#include "t6club/game/court.hpp"
#include "t6club/game/proportions.hpp"
#include "t6club/game/side.hpp"
#include "t6club/game/skin.hpp"

namespace T6::game {

struct Appearance {
    Skin skin;
    Proportions shape;
    bool skirt = false;
    // The shirt number, 0 to kMaxNumber; kNoNumber for a plain shirt. Not drawn yet.
    int number = -1;
};

inline constexpr int kNoNumber = -1;
inline constexpr int kMaxNumber = 99;

// What a menu lets a slider reach; the scale itself has no ceiling.
inline constexpr float kMenuTraitLimit = 1.5f;

// What a menu lets a slider reach for a trait of a body, from the content file. A trait whose range is not declared (both ends) cannot be
// changed in a menu: its slider is off and its value is 0, the authored mesh.
struct Range {
    float low = 0.0f;
    float high = 0.0f;
    bool declared = false;

    float fit(float value) const { return declared ? base::clamp(value, low, high) : 0.0f; }
};

struct Limits {
    std::array<std::array<Range, kTraits.size()>, 2> ranges{};

    Range& of(Body body, Trait trait) { return ranges[static_cast<std::size_t>(body)][static_cast<std::size_t>(trait)]; }
    const Range& of(Body body, Trait trait) const { return ranges[static_cast<std::size_t>(body)][static_cast<std::size_t>(trait)]; }
};

inline constexpr std::array<Trait, 3> kMenuTraits{Trait::Silhouette, Trait::Bust, Trait::Glutes};

// A body's whole starting look: its proportions, its own skin and the skirt that goes with the feminine one.
constexpr Appearance appearance_for(Body body) { return {skin_for(body), preset(body), body == Body::Feminine}; }

// Without a content file everyone starts as the authored mesh (every trait 0), the masculine body at home and the feminine away.
struct Roster {
    Appearance home{skin_for(Body::Masculine), {}, false};
    Appearance away{skin_for(Body::Feminine), {}, false};
    Limits limits;
};

struct Player {
    Side side;
    Appearance appearance;
};

class Match {
public:
    explicit Match(Roster roster, Court court = {})
        : court_{court}, limits_{roster.limits}, players_{Player{Side::Home, roster.home}, Player{Side::Away, roster.away}} {}

    const Court& court() const { return court_; }
    const Player& player(Side side) const { return players_[index_of(side)]; }
    const Limits& limits() const { return limits_; }

    void pick_skin(Side side, Skin skin) { players_[index_of(side)].appearance.skin = skin; }
    void toggle_skirt(Side side) { players_[index_of(side)].appearance.skirt = !players_[index_of(side)].appearance.skirt; }
    void set_skirt(Side side, bool on) { players_[index_of(side)].appearance.skirt = on; }
    void reshape(Side side, const Proportions& shape) { players_[index_of(side)].appearance.shape = shape; }
    void body_preset(Side side, Body body) {
        Appearance& look = players_[index_of(side)].appearance;
        const int number = look.number;
        look = appearance_for(body);
        look.number = number;
    }
    void set_number(Side side, int number) { players_[index_of(side)].appearance.number = base::clamp(number, kNoNumber, kMaxNumber); }
    void set_trait_limited(Side side, Trait trait, float value) {
        value_of(players_[index_of(side)].appearance.shape, trait) = base::clamp(value, -kMenuTraitLimit, kMenuTraitLimit);
    }
    void set_trait_in_band(Side side, Body body, Trait trait, float value) {
        value_of(players_[index_of(side)].appearance.shape, trait) = limits_.of(body, trait).fit(value);
    }
    // What a menu shows for `body`: every menu trait pulled into its declared range, or back to 0 where there is none.
    void fit_to_menu(Side side, Body body) {
        Proportions& shape = players_[index_of(side)].appearance.shape;
        for (Trait trait : kMenuTraits) value_of(shape, trait) = limits_.of(body, trait).fit(value_of(shape, trait));
    }

private:
    Court court_;
    Limits limits_;
    std::array<Player, 2> players_;
};

}
