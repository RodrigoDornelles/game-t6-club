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
};

// What a menu lets a slider reach; the scale itself has no ceiling.
inline constexpr float kMenuTraitLimit = 1.5f;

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
    void body_preset(Side side, Body body) { players_[index_of(side)].appearance = appearance_for(body); }
    void set_trait_limited(Side side, Trait trait, float value) {
        value_of(players_[index_of(side)].appearance.shape, trait) = base::clamp(value, -kMenuTraitLimit, kMenuTraitLimit);
    }

private:
    Court court_;
    std::array<Player, 2> players_;
};

}
