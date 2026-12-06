#pragma once

#include <array>
#include <limits>
#include <cstdint>
#include <optional>

#include "t6club/game/side.hpp"

namespace T6::game {

inline constexpr unsigned kGamePoints = 11;
inline constexpr unsigned kDeucePoints = 10;
inline constexpr unsigned kDefaultBestOf = 3;
// A best_of of this plays on until somebody quits: no game ever ends the match.
inline constexpr unsigned kInfiniteMatch = 0;

enum class PointResult : std::uint8_t { Point, Game, Match, Ignored };

// ITTF singles scoring: a game goes to 11 with a lead of 2, a match to the majority of `best_of` games. The server is derived from the
// points played, never stored.
class Score {
public:
    explicit Score(unsigned best_of = kDefaultBestOf, Side first_server = Side::Home);

    PointResult point_to(Side side);

    unsigned points(Side side) const { return points_[index_of(side)]; }
    unsigned games(Side side) const { return games_[index_of(side)]; }
    // The game that was just finished (kept after the match ends so a screen can show 11-7).
    unsigned last_game_points(Side side) const { return last_game_[index_of(side)]; }
    unsigned best_of() const { return infinite_ ? kInfiniteMatch : best_of_; }
    bool infinite() const { return infinite_; }
    unsigned game_number() const { return games_[0] + games_[1] + (finished() ? 0 : 1); }
    Side server() const;
    bool deciding_game() const { return games_[0] == wins_needed() - 1 && games_[1] == wins_needed() - 1; }
    bool deuce() const { return points_[0] >= kDeucePoints && points_[1] >= kDeucePoints; }
    // Ends change after every game, and in the deciding game when someone first reaches 5.
    bool ends_swapped() const;
    bool finished() const { return winner_.has_value(); }
    std::optional<Side> winner() const { return winner_; }

private:
    unsigned wins_needed() const { return infinite_ ? std::numeric_limits<unsigned>::max() : best_of_ / 2 + 1; }

    unsigned best_of_;
    bool infinite_;
    std::array<unsigned, 2> points_{};
    std::array<unsigned, 2> games_{};
    std::array<unsigned, 2> last_game_{};
    Side first_server_;
    bool swapped_in_decider_ = false;
    std::optional<Side> winner_;
};

}
