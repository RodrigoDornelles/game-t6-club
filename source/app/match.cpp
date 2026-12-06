#include <algorithm>
#include <string>

#include "app/layout.hpp"
#include "app/screens.hpp"
#include "i18n/catalog.hpp"

namespace T6::app {

namespace {

constexpr float kResultDelay = 1.6f;
constexpr float kToastLife = 2.8f;
constexpr unsigned kLeadPoints = game::kDeucePoints;

constexpr std::array<std::string_view, 3> kStakes{"", "Game point", "Match point"};

// What a point is worth to whoever leads: the next one wins the game (and the match, if the games are already one short).
int stakes_of(const game::Score& score, game::Side side) {
    const game::Side other = game::opposite(side);
    const bool game_point = score.points(side) >= kLeadPoints && score.points(side) > score.points(other);
    const bool last_game = !score.infinite() && score.games(side) == score.best_of() / 2;
    return game_point ? 1 + static_cast<int>(last_game) : 0;
}

// Toasts are rare, so building the text here costs nothing that matters; what is shown lives in the match state.
void say(MatchState& match, const std::string& text) {
    const std::size_t size = std::min(text.size(), match.toast_text.size());
    std::copy_n(text.data(), size, match.toast_text.data());
    match.toast = {match.toast_text.data(), size};
    match.toast_age = 0.0f;
}

void announce(App& app) {
    MatchState& match = app.match;
    const game::Score& score = app.game.score();
    const game::Lineup& lineup = app.session.lineup;

    int stakes = 0;
    game::Side holder = game::Side::Home;
    for (game::Side side : game::kSides) {
        const int mine = score.finished() ? 0 : stakes_of(score, side);
        if (mine > stakes) {
            stakes = mine;
            holder = side;
        }
    }
    if (stakes > match.stakes) app.play(stakes == 1 ? Cue::GamePoint : Cue::MatchPoint);
    else if (app.game.rally().points() != match.seen_points) app.play(Cue::PointScored);
    match.seen_points = app.game.rally().points();
    if (stakes > match.stakes) say(match, i18n::format("{0} · {1}", {i18n::tr(kStakes[static_cast<std::size_t>(stakes)]), i18n::tr(full_name(lineup, holder))}));
    match.stakes = stakes;

    const unsigned games = score.games(game::Side::Home) + score.games(game::Side::Away);
    if (games > match.games_played && !score.finished()) {
        const game::Side taker = score.last_game_points(game::Side::Home) > score.last_game_points(game::Side::Away) ? game::Side::Home : game::Side::Away;
        say(match, i18n::format("Game to {0} · {1} – {2}", {i18n::tr(full_name(lineup, taker)), std::to_string(score.games(game::Side::Home)), std::to_string(score.games(game::Side::Away))}));
    }
    match.games_played = games;
    match.toast_age += app.dt;
}

}

namespace {

constexpr float kStrokeLabelLife = 1.3f;
constexpr float kStrokeLabelRise = 0.55f;
constexpr float kStrokeLabelFadeIn = 0.12f;
constexpr float kStrokeLabelFadeOut = 0.45f;

// Every stroke played since the last frame becomes a label at the ball, when the player asked for them.
void track_strokes(App& app) {
    MatchState& match = app.match;
    for (StrokeLabel& label : match.labels) label.age += app.dt;
    const game::Rally& rally = app.game.rally();
    if (rally.moves() == match.seen_moves) return;
    match.seen_moves = rally.moves();
    if (rally.moves() == 0 || app.settings().stroke_names == settings::StrokeNames::Off) return;
    const game::Move& move = game::kMoves[rally.last_move(rally.last_mover())];
    StrokeLabel& label = match.labels[match.next_label];
    match.next_label = (match.next_label + 1) % match.labels.size();
    label.text = std::string{i18n::tr(titled(move.name))};
    label.origin = rally.ball().position;
    label.age = 0.0f;
}

void draw_stroke_labels(const App& app, ui::DrawList& list) {
    const ui::Theme& theme = list.theme();
    const ui::Vec2 size = list.screen().size();
    for (const StrokeLabel& label : app.match.labels) {
        if (label.age >= kStrokeLabelLife) continue;
        const auto at = app.game.project(label.origin + base::Vec3{0.0f, kStrokeLabelRise * ui::smooth(label.age / kStrokeLabelLife), 0.0f});
        if (!at) continue;
        const float fade = std::min(label.age / kStrokeLabelFadeIn, (kStrokeLabelLife - label.age) / kStrokeLabelFadeOut);
        const float width = list.typography().measure(ui::TextStyle::Strong, label.text) + 28.0f;
        const ui::Rect pill{at->x * size.x - width * 0.5f, at->y * size.y - 17.0f, width, 34.0f};
        list.set_opacity(std::clamp(fade, 0.0f, 1.0f));
        list.rect(pill, theme.hud, 17.0f);
        list.label(pill, ui::TextStyle::Strong, label.text, theme.accent, ui::Align::Center);
    }
    list.set_opacity(1.0f);
}

}

void run_match(App& app, const ui::NavInput&, ui::DrawList& list) {
    const game::Game& game = app.game;
    if (game.finished()) {
        app.match.won_for += app.dt;
        if (app.match.won_for >= kResultDelay) {
            go(app, Screen::Finished);
            return;
        }
    } else if (app.start_pressed) {
        push(app, Screen::Pause);
        return;
    }

    announce(app);
    track_strokes(app);
    const game::Score& score = game.score();
    const game::Lineup& lineup = app.session.lineup;
    ui::draw(list, ui::ScorePill{short_name(lineup, game::Side::Home), short_name(lineup, game::Side::Away), static_cast<int>(score.points(game::Side::Home)),
                                 static_cast<int>(score.points(game::Side::Away)), static_cast<int>(score.server())});
    if (app.match.toast_age < kToastLife) ui::draw(list, ui::Toast{app.match.toast, app.match.toast_age, kToastLife});
    draw_stroke_labels(app, list);
}

}
