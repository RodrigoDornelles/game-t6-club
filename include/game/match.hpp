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

struct Roster {
    Appearance home{Skin::SkaterMasculine, preset(Body::Masculine), false};
    Appearance away{Skin::TankFeminine, preset(Body::Feminine), true};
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
    void reshape(Side side, const Proportions& shape) { players_[index_of(side)].appearance.shape = shape; }

private:
    Court court_;
    std::array<Player, 2> players_;
};

}
