#include "t6club/game/score.hpp"

#include <algorithm>

namespace T6::game {

namespace {

constexpr unsigned kSwitchPoints = 5;
constexpr unsigned kServesEach = 2;
constexpr unsigned kDeuceTotal = 2 * kDeucePoints;

constexpr unsigned lead(unsigned a, unsigned b) { return a > b ? a - b : b - a; }

}

Score::Score(unsigned best_of, Side first_server)
    : best_of_{std::max(1u, best_of) | 1u}, infinite_{best_of == kInfiniteMatch}, first_server_{first_server} {}

Side Score::server() const {
    const unsigned total = points_[0] + points_[1];
    const unsigned turn = total < kDeuceTotal ? total / kServesEach : total;
    return turn % 2 == 0 ? first_server_ : opposite(first_server_);
}

bool Score::ends_swapped() const { return ((games_[0] + games_[1]) % 2 == 1) != swapped_in_decider_; }

PointResult Score::point_to(Side side) {
    if (finished()) return PointResult::Ignored;
    const std::size_t i = index_of(side);
    const std::size_t o = index_of(opposite(side));
    ++points_[i];
    if (deciding_game() && points_[i] == kSwitchPoints && points_[o] < kSwitchPoints) swapped_in_decider_ = true;
    if (points_[i] < kGamePoints || lead(points_[i], points_[o]) < 2) return PointResult::Point;

    last_game_ = points_;
    ++games_[i];
    if (games_[i] >= wins_needed()) {
        winner_ = side;
        return PointResult::Match;
    }
    points_ = {};
    swapped_in_decider_ = false;
    first_server_ = opposite(first_server_);
    return PointResult::Game;
}

}
