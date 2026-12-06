# Table Tennis Rules: Video Game Reference (Singles)

Source basis: ITTF Laws of Table Tennis (Chapter 2 of the ITTF Statutes; 2025/2026 editions), as summarised in the sources at the end. Section numbers are omitted because the official PDF could not be parsed; verify exact wording against it before shipping rule-critical behaviour.

## 1. Scoring

- A game is won at 11 points with a lead of at least 2.
- At 10-10 (deuce), play continues until one side leads by 2.
- A match is best of 5 or best of 7 games (best of 3 is used in some events).
- First server is decided by a toss or similar; the winner chooses serve, receive, or ends.
- Serve changes every 2 points. From 10-10 (deuce), serve changes every 1 point.
- Ends are changed after each game. In the deciding game, ends are also changed when either player first reaches 5 points.
- In the next game, the player who received first in the previous game serves first.

## 2. What makes a point

Serve:
- Ball rests on the open, stationary free palm, is tossed nearly vertically at least 16 cm, with no spin.
- Ball is struck on the way down, bounces first on the server's half, then on the receiver's half, and passes over or around the net assembly.
- Ball is behind the server's end line and above the playing surface until struck; the server's body or clothing must not hide it.
- Serve touching the net but otherwise legal = let (replay, no point, no limit).
- Other illegal serve = fault, point to receiver. Repeated doubt after a warning = point to receiver.

Lets (replay, no point): correct serve touches net; receiver not ready; outside disturbance; umpire stops play.

Point lost by a player if:
- Fails a legal serve or return.
- Ball bounces twice on their own half (double bounce).
- Ball is hit back without landing on the opponent's half.
- Ball touches the player's body or clothing while in play (racket and racket hand excepted), or the player obstructs the ball.
- Player hits the ball twice in succession.
- Player's free hand touches the playing surface.
- Player moves the table or touches the net assembly.
- Ball goes past the opponent's end line without touching their half.

Volleys (hitting before the bounce) are legal; the ball must still land on the opponent's half.

Edge balls:
- Ball touching the top edge (or white boundary lines) is in play.
- Ball touching a vertical side face of the table is out, so the point goes to the opponent.

Ignore for a first version: expedite system, unrubbered/racket rules, doubles order, playing-area and racket details.

## 3. Equipment dimensions

- Table: 2.74 m x 1.525 m, height 0.76 m.
- Net: 15.25 cm above the playing surface.
- Ball: 40 mm diameter, 2.7 g.

## 4. What to implement in a first version (scripted rally decides points)

Minimal Score state machine:

- Fields: `scoreA`, `scoreB` (ints), `gamesA`, `gamesB`, `firstServerOfGame` (A or B), `gameIndex`, `bestOf` (3, 5 or 7), `gameOver`, `matchOver`.
- Derived: `totalPoints = scoreA + scoreB`; `server = f(firstServerOfGame, totalPoints)`; `endsSwapped` flag.
- Transition `pointWon(p)`: increment `score[p]`, then:
  1. If `max >= 11` and `|scoreA - scoreB| >= 2`: game over, increment `games[p]`.
  2. If game over and `games[p] > bestOf / 2`: match over.
  3. If game not over and deciding game and `score[p] == 5` (first to 5): swap ends.
  4. If game over and match not over: swap ends, reset scores, `gameIndex++`, and set next `firstServerOfGame` to the player who received first in the finished game.
- Server derivation (n = totalPoints, first server F):
  - If n < 20: server = F if floor(n/2) is even, else the other player.
  - If n >= 20: at 10-10 the 2-point rotation for point 21 gives F's pattern; from point 21 onward, server alternates each point. Equivalent: `server(n) = (floor(n/2) even) ? F : other` for n < 20; for n >= 20, `server = F` if `(n - 20)` is even, else the other.
- Rally resolution: the scripted rally returns the winner; feed it to `pointWon`. Serve faults and receive faults are just a point to the non-faulting side.

Rules to ignore for now: expedite, doubles, let counting (a let just replays the serve without changing the score), racket and rubber rules, warnings, timeouts, and the one-minute break between games (can be a simple fixed delay).

Serve rotation examples (first server A; "Next server" = who serves the next point):

| Score | Total n | Next point | Next server |
|-------|---------|------------|-------------|
| 0-0   | 0       | 1          | A           |
| 1-0   | 1       | 2          | A           |
| 1-1   | 2       | 3          | B           |
| 2-2   | 4       | 5          | A           |
| 5-4   | 9       | 10         | A           |
| 9-9   | 18      | 19         | B           |
| 10-10 | 20      | 21         | A           |
| 10-11 | 21      | 22         | B           |
| 11-11 | 22      | 23         | A           |
| 12-11 | 23      | 24         | B           |

Note: the deuce-phase rows (10-10 onward) assume the server alternates every point after 20 points, starting with A at 10-10.

## Sources

- ITTF Handbook / Statutes (Laws of Table Tennis): https://www.ittf.com/handbook/
- Table Tennis England, Laws of Table Tennis 2026-27 (PDF): https://www.tabletennisengland.co.uk/content/uploads/2026/07/Laws-of-Table-Tennis-2026-27.pdf
- ITTF Rules, Chapter 2 (megaspin mirror, 2025): https://cdn.megaspin.net/rules/pdf/2025/ittf-rules-2.pdf
- PingSkills, The Rules of Table Tennis: https://www.pingskills.com/blog/the-rules-of-table-tennis
- Wikipedia, Table tennis: https://en.wikipedia.org/wiki/Table_tennis
- Olympics.com, Table tennis rules and regulations: https://olympics.com/en/news/table-tennis-rules-regulations-how-to-play-official-laws-serve
