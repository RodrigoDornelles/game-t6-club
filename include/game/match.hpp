#pragma once

#include <array>

#include "game/court.hpp"
#include "game/proportions.hpp"
#include "game/side.hpp"
#include "game/skin.hpp"

namespace pingping::game {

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

// The band a menu keeps the feminine body's silhouette, bust and glutes in (never back to the authored mesh, never past what reads well).
// The masculine body has no band yet: in a menu it stays the authored mesh, every trait 0.
inline constexpr float kFeminineMenuLow = 0.1f;
inline constexpr float kFeminineMenuHigh = 1.5f;
inline constexpr std::array<Trait, 3> kMenuTraits{Trait::Silhouette, Trait::Bust, Trait::Glutes};

// A body's whole starting look: its proportions, its own skin and the skirt that goes with the feminine one.
constexpr Appearance appearance_for(Body body) { return {skin_for(body), preset(body), body == Body::Feminine}; }

struct Roster {
    Appearance home = appearance_for(Body::Masculine);
    Appearance away = appearance_for(Body::Feminine);
};

struct Player {
    Side side;
    Appearance appearance;
};

class Match {
public:
    explicit Match(Roster roster, Court court = {})
        : court_{court}, players_{Player{Side::Home, roster.home}, Player{Side::Away, roster.away}} {}

    const Court& court() const { return court_; }
    const Player& player(Side side) const { return players_[index_of(side)]; }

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
    void set_trait_in_band(Side side, Trait trait, float value) {
        value_of(players_[index_of(side)].appearance.shape, trait) = base::clamp(value, kFeminineMenuLow, kFeminineMenuHigh);
    }
    // What a menu shows for `body`: the feminine menu traits pulled into their band, the masculine shape back to the authored mesh.
    void fit_to_menu(Side side, Body body) {
        Proportions& shape = players_[index_of(side)].appearance.shape;
        if (body == Body::Masculine) {
            shape = {};
            return;
        }
        for (Trait trait : kMenuTraits) value_of(shape, trait) = base::clamp(value_of(shape, trait), kFeminineMenuLow, kFeminineMenuHigh);
    }

private:
    Court court_;
    std::array<Player, 2> players_;
};

}
