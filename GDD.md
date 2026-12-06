# Ping Pong — stroke, fairplay and strength design

How a stroke is made, what it costs, and how playing clean or dirty changes the opponent. Everything numeric lives in one table
(`include/t6club/game/moves.hpp`, `kMoves`) plus a handful of constants named in the sections below; tuning is editing numbers.

## 1. Pillars

- Two ways to play that live in the same pad because they never use the same button: the **remote** (one action button and four arrows,
  every stroke is a chord) and the **joystick** (a button per kind of stroke, a jump button, two sticks). The player moves freely; the
  left stick (joystick only) is a tendency, never a movement.
- The way you play is a statement. Safe dead balls build **fairplay**, dirty strokes build **antigame**, and a bot that has been played
  dirty against answers in kind.
- Errors are physical, never rolled: a stroke fails because the body could not get there or the timing was off, not because of a die.
- Strength comes from the release, not from pressing early: timing is the moment the button is released (or the last tap lands), and the
  only question after that is whether the player can reach the ball.

## 2. Controls

Two schemes share the pad. Nothing in one needs a button of the other, so there is no mode switch: use whichever buttons you have.

| | Remote | Joystick |
| --- | --- | --- |
| strokes | **A** (OK) as the action button, read as a chord (2.2); the **D-pad** is the four arrows | the same, plus a button per kind of stroke (2.3) |
| jump | none | **L1**, held it keeps hopping |
| where to stand | none (the player decides) | **left stick**, the tendency |
| camera | none while playing | **right stick** orbits and tilts, **L2** brings it closer, **R2** takes it away |

The menu will show the two schemes in two tabs, one for each (not built yet: the core has no text drawing; the tabs are specified here
so that the pad is designed as a whole).

Pressing A at any moment, even with a ball on its way, takes the home player over from the bot (the press that takes over is not
counted as a stroke, and a stroke the bot had planned is dropped); START gives it back, and a bot that gets control mid-ball plans a
stroke at once. Outside human mode the buttons keep their tuning jobs: B and the keyboard keys cycle skins, X / Y pick the player and
trait being tuned, L1 / R1 step it down / up, L3 / R3 change aggression, SELECT puts the skirt on or off, and either stick or the D-pad
moves the camera. In human mode those buttons are strokes and jump, so tuning is off. The home skin is cycled with the keyboard key `H`.
Left and right are the player's own, as seen from behind them; up is toward the net, down toward themselves.

### 2.1 Jump and the tendency (joystick)

The ball is "far" while it is on its way to the opponent (and always between points). It is "near" from the moment the opponent hits it,
so the next chord can be started at once, however early; see 2.2.

| Input | Effect |
| --- | --- |
| L1 pressed | a small hop (`Rally::jump`, 4 cm): a dip, the push-off, a short flight with the feet staying as wide as they were, a soft landing; 0.28 s cooldown, a little stamina |
| L1 held | keeps hopping every 0.30 s until released (a hop asked for in the air goes off from the next touchdown, so the rhythm is steady); works with the ball going away or coming |
| left stick (any time) | the **tendency**: where the player *wants* to stand (left/right, closer to the table/back), not a movement |

The action button no longer jumps. A hold started while the ball is still going away is not lost: it is charging when the ball comes, and
it goes off by itself as it arrives (2.2).

- Each hop adds 0.2 to the player's **hop tendency** (max 1, fades 0.08 per second). When the ball arrives a player with a high hop
  tendency is more agile: runs up to 30 % faster, reacts 0.04 s sooner, and does the split-step hop (now with a dip before it) with a
  higher chance and height.
- The stick moves the tendency at 2.5 per second. Left/right shifts the resting position by up to 0.32 m, closer/back by 0.25 m and
  moves where the ball is met by 0.20 m. Bots have their own tendencies that drift a little each point. The right stick orbits the
  camera in human mode (in bot mode either stick or the D-pad does).
- Feet never slide in the air: no step starts until both feet are back on the floor, and then only one foot at a time slides while the
  other carries the weight.

### 2.2 Ball near — the chord

Once the ball is coming the action button is read as a **chord**, and the arrows held when it starts pick the stroke:

| Chord | Pattern in the table | Notes |
| --- | --- | --- |
| tap | `taps(1)` | commits `kChordGap` = 0.16 s after the release, unless another tap follows or the ball does not leave time for one (below) |
| double tap | `taps(2)` | |
| triple tap | `taps(3)` | commits at once on the third press (not on its release) |
| hold | `hold()` | counts as a hold after `kHoldTime` = 0.18 s; released = commit |
| arrow + any of the above | `taps(n, Dir::Left)`, `hold(Dir::Down)`, ... | the direction held with the first press (or within 0.15 s before it) |

The chord never waits past what the ball allows. Each stroke has a latest moment to be committed and still be swung to a Perfect contact
(`latest_commit(move)` in `rally.hpp`: `kQuickest` x its swing time, less the Perfect window), and a person needs at least `kRetap` = 0.09 s
to tap again. So the controller, which is told the time to contact, commits the taps made so far as soon as another tap could no longer
arrive before the *next* stroke's latest moment (a tap to a double: about 0.15 s left; a double to a triple: about 0.19 s), and at once on
a press made when that is already so. A single tap is therefore never late because of the chord wait: it plays like X or Y from about
0.1 s before the ball on, and a chord started too late degrades to the stroke that still fits (the double tap becomes a push) instead of
missing. Presses made with the ball far away, and every chord that fits in the time, behave as before. A hold started with less than
about 0.33 s to the ball cannot charge in time and counts as a tap too. (Measured with a scripted player at 60 fps and +-40 ms of jitter:
before, A taps pressed less than 0.30 s before the ball never connected; now A push, X and Y connect from 0.10 s, the same window.)

Chords are sequences, never two buttons at once (the joystick's other buttons are not chords). A chord with no stroke of its own falls back to the same count without the direction.
While a stroke is on its way (the swing) the button does nothing. The count starts when the ball is near, not after the bounce: the
bounce is already past for a ball that is that close, and a chord needs up to 0.5 s to finish before the swing.

The commit (`Rally::commit`) starts a swing of `kSwingTime` = 0.32 s times the stroke's `swing`; the contact is where the ball is
when it ends. Finishing a chord early is not punished: a stroke committed with the ball still far waits, the player keeps the loaded
stance, and the swing starts exactly when it will end on the ball. One committed late is swung faster (down to 78 % of its time).
What is left of the timing is the player's clumsiness, a delay behind the ball of 0.012 s + 0.03 s x the stroke's `difficulty` + 0.05 s
x how unbalanced the player is, so hard strokes and unbalanced bodies land Good instead of Perfect, and a delay too big is a Poor or
a Whiff. Bots keep their own timing and its error.

A hold goes off by itself as the ball arrives, with whatever charge it has then. Held for 0.25 s after the charge is full, the charge
sags to half, the player gets restless and bounces on the spot, which steadies the body faster: that stroke is a medium one.

### 2.3 Joystick buttons

A is still the action button with its whole chord grammar. The other face buttons are shortcuts that need no chord, so they are faster
(no 0.16 s wait to see whether another tap follows), and the arrow held with a stroke button gives the stroke its effect:

| Button | Pressed | With an arrow |
| --- | --- | --- |
| **A** normal | the chord grammar of 2.2 | as in 2.2 |
| **B** strong | winds up while held (tension, charge up to 0.5 s) and plays on release; goes off by itself as the ball arrives | left / right: **curl** with that side's spin; up: **rocket**; otherwise **power** |
| **X** light | plays at once, a light quick stroke | left / right: **slice** (light sidespin to that corner); up: **counter**; down: **block** |
| **Y** block | plays at once, a **block** | none |
| **R1** malice | held with any stroke button: the dirty version of that stroke | A or B: **killer**; X: **drop**; Y: **pest** |
| **L1** | jump | |
| **L2 / R2** | camera closer / further | |

**R1 is the malice button** (the joystick's way to play dirty on purpose). It does not add a stroke, it chooses the dirty one: the stroke
that is hardest to return (killer) on the normal and strong buttons, the dead ball that dies at the net (drop) on the light one, and the
**pest** on the block, a dead backspin ball put in the far corner away from the opponent so they have to stretch for it (`diff` 0.55,
antigame +0.35, fairplay −0.25, `slow` 0.25). Played without R1 the same buttons are honest. On the remote the dirty strokes are the
triple tap and down + double tap, as before. Bots play the dirty strokes by the usual taste × dirt appetite, the pest included.

### 2.4 Hold: tension and release

Holding the action button (after 0.18 s) loads the stroke: the shoulder tenses and rises, the elbow lifts, the paddle is drawn back and the
player turns side-on, more the longer it is held (full after 0.5 s more). Releasing commits **power**; a longer hold gives a faster ball
(flight time down to 12 %) with spin from −20 % (a bare hold) to +20 % (fully charged). There is no bonus for pressing early.

### 2.5 Mouse and touch

A pointer is a third way to hold the same action button: `game/gesture.hpp` turns it into taps and holds of the action button and an arrow
held with them, so the chord rules of 2.2 apply unchanged (it plays Home; Away stays on port 1). A click is a tap, click-click two,
click-click-click three; down for 0.18 s without moving is a hold, power after the same 0.18 s the button needs; a drag (7 % of the shorter
side) holds the arrow of its direction for the stroke, and a click after the drag adds a tap. A stroke is sent 0.25 s after the last
click or drag so that the next click can join it (the cost of reading a chord from a pointer; the controller adds its own 0.16 s).

| Gesture | Stroke |
| --- | --- |
| click / click-click / click-click-click | push / snap / killer |
| press and hold | power |
| drag down / drag down then click | block / drop |
| drag up / drag up then click | counter / rocket |
| drag left or right / then click | angle / curl |

## 3. The strokes

Each row of `kMoves` is a stroke. Columns: **speed** scales the flight time (below 1 is faster), **spin** the spin it puts on the ball,
**swing** the time from commit to contact, **diff** the difficulty, then what playing it does: **agg**ression, **fair**play and
**anti**game are added to the player's meters, **bal**ance and **slow** are penalties on movement. **Taste** is how often a bot reaches
for it before its mood is counted.

| Stroke | Chord | Ball | speed | spin | swing | diff | agg | fair | anti | bal | slow | taste |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| push | tap | balanced topspin, the safe default | 1.12 | 0.60 | 0.78 | 0.10 | 0 | +0.04 | 0 | 0.02 | 0 | 1.6 |
| power | hold | heavy topspin, charged | 0.82 | 1.25 | 1.00 | 0.35 | +0.12 | 0 | 0 | 0.22 | 0.10 | 1.0 |
| snap | tap tap | fast flat topspin | 0.76 | 1.00 | 0.84 | 0.40 | +0.10 | 0 | 0 | 0.12 | 0 | 1.0 |
| killer | tap tap tap | the spot the opponent can reach least | 0.78 | 1.00 | 1.10 | 0.70 | +0.15 | −0.20 | +0.30 | 0.18 | 0.35 | 0.5 |
| angle left / right | left / right + tap | to that corner | 0.90 | 1.10 | 0.95 | 0.30 | +0.05 | 0 | +0.02 | 0.08 | 0 | 0.7 |
| counter | up + tap | fast, to the far corner away from the opponent | 0.72 | 0.70 | 0.70 | 0.55 | +0.18 | 0 | +0.05 | 0.20 | 0.10 | 0.5 |
| block | down + tap | dead ball, short backspin | 1.00 | 0.50 | 0.70 | 0.20 | −0.15 | +0.15 | 0 | 0 | 0 | 0.6 |
| drop | down + tap tap | dead ball that dies next to the net | 0.85 | 0.80 | 0.90 | 0.85 | −0.05 | −0.35 | +0.45 | 0.05 | 0.30 | 0.5 |
| rocket | up + tap tap | very fast, to the end of the table | 0.70 | 0.80 | 0.80 | 0.60 | +0.20 | −0.05 | +0.10 | 0.25 | 0.15 | 0.5 |
| curl left / right | left / right + tap tap | heavy sidespin curving to that side, shallow | 1.00 | 1.80 | 0.90 | 0.40 | +0.04 | +0.02 | +0.02 | 0.15 | 0 | 0.4 |
| slice left / right | X + left / right | light sidespin to that corner | 1.08 | 1.40 | 0.80 | 0.20 | 0 | +0.03 | 0 | 0.04 | 0 | 0.5 |
| pest | R1 + Y | dead backspin to the far corner away from the opponent | 0.95 | 0.90 | 0.70 | 0.55 | −0.10 | −0.25 | +0.35 | 0.04 | 0.25 | 0.4 |

- **killer** is the dirtiest stroke that is not a deliberately dirty one (`drop`): it looks at every spot of the far side (11 across, two
  depths) and picks the one the opponent can reach least, given where they are, how balanced and how fast. It penalises the player's
  movement (`slow`), like the drop.
- **drop** is the dirty dead ball: it bounces early, right at the net, so the opponent has to run in and lean over the table (the receiver
  steps up to 1.2 m forward, leans the torso and reaches). It is the hardest stroke to hit well (`diff` 0.85) and the most dishonest.
- **block** is the honest dead ball: safe, calms the player down and raises their fairplay.
- **pest** is the dead ball that makes the opponent stretch sideways instead of running in: the dirty cousin of the block (`Key::Block`,
  played with R1).
- A stroke being **dirty** means `anti` above 0.1 (`dirty()`): killer, drop and pest.
- A plain double tap played with no hops before it (hop tendency under 0.2) adds a little antigame (+0.05); with some hops before it the
  stroke is clean: the balance cost is halved and the ball 6 % faster.

## 4. Meters

All per player, 0..1.

| Meter | Goes up with | Goes down | Does |
| --- | --- | --- | --- |
| aggression | `agg` of strokes played (bots take 35 %) | fades toward the player's personality or toward 0.5 each point | temperament: stance, hops, power, how early the ball is taken, how often a bot picks hard strokes |
| fairplay | `fair` of strokes played | drifts to 0.5 (12 % per point) | reputation; a bot's own `honesty` is where it starts |
| antigame | `anti` of strokes played | ×0.6 per point | how dirty the player has been |
| grudge (hidden, shown through antigame) | a dirty stroke played against the player: 60 % of its `anti` | ×0.8 per point | a bot's wish to play dirty back |

`Rally::antigame(side)` returns the larger of the player's own antigame and their grudge, so a bot that has been played dirty against
shows as antigame even if it has played clean.

**Dead-ball streak.** Each safe dead ball (`block`) adds one to the player's streak; any other stroke resets it. A dirty stroke played
on top of a streak is multiplied by `1 + 0.8 × min(streak, 3)` (up to ×3.4) in aggression, fairplay loss, antigame and the grudge it
causes. Throwing several honest dead balls and then a dirty one is the way to get a large effect, and it is punished accordingly.

**Bot honesty** (`Rally::honesty`) is a trait from 0.35 to 0.95. A bot's appetite for dirty strokes is
`0.55 × (1 − honesty) + 0.9 × grudge`, and the weight of a dirty stroke is `0.04 + 1.2 × appetite²` (at most 1.6) against the usual 1 × taste.
An honest bot essentially never plays dirty; a dishonest one does it sometimes; once played dirty against, anyone does.

## 5. Movement penalties

| Penalty | Cost | Effect |
| --- | --- | --- |
| balance | the stroke's `bal`, and 0.85 × (what the legs could not cover / 0.7 m) after a stretch | reaction up to 0.15 s slower and run speed down to 50 %; the player stays crouched (up to 0.11 height) and rises slowly (the rise rate drops with fatigue) |
| slow | the stroke's `slow`, fading 1.2 per second | run speed down to half in the reach model (and 65 % in the animation), so the next ball is harder to reach |

Balance recovers 0.9 per second (twice that between points). Hard strokes cost a little balance, spin and the two dirty strokes cost more.
Both strokes hurt the *hitter*: a dirty stroke is a gamble that pays only if the point ends.

## 6. Reaching the ball

Failure is geometric (`Rally::reach_stretch`, `depth_stretch`): after its own shot the receiver drifts back toward its centre, needs 0.12 s to
read the new ball, then runs at 2.4 m/s (scaled by agility, plus one extra step of 0.12 m) to where a forehand or backhand wants the ball. What the legs cannot cover is
**stretch**, beyond a comfortable 0.25 m of arm. A ball that ends up on top of the body counts too. Stretch gives the contact:
under 0.10 m perfect, then good (0.10), poor (0.20), whiff (0.32). Timing is the other axis: the contact is perfect within
0.04 s of the ideal moment, good within 0.10 s, poor within 0.20 s, scaled by `1 − 0.25 × diff`. The worse of the two counts. A poor
stroke is floaty, long or into the net; a good one is a little off its target and spin.

A ball that dies next to the net asks for depth: the player needs to come in up to 1.2 m and lean 0.45 m over the table, at 2 m/s.

## 7. Bots

A bot decides on its stroke when the previous ball leaves the opponent's paddle (`Rally::choose_move`), weighting every stroke by taste, by how
much its aggression likes the stroke's `agg` and by honesty and grudge for dirty ones. It then presses at the right moment (a harder stroke
a hair off, `diff × 0.02` s); a stroke with taps or a hold starts earlier by the time that chord takes. The point scripted to end still ends
with a stroke the receiver cannot return.

## 8. What the animation shows

- Holding: shoulder tension, raised elbow, paddle back, side-on turn, growing with the charge.
- Jump (`behavior/hop.hpp`): a closed-form hop of 3 to 5 cm: dip, push-off with the heels rising, ballistic flight, landing dip. Real split steps lift 5 cm at most and keep the feet's width, so they never come together. In the air the feet travel with the body (no steps start, nothing is chased) and ease toward the stance they land in; a high hop tendency makes the split-step bigger and likelier.
- Tendency: the resting position and how close to the table the player stands.
- Preparation (`Rally::heft`): the moment a stroke is chosen (a hold knows its strength from its charge, a queued stroke from its move)
  the body winds up for it, whatever the ball is doing: elbow up, shoulder turned away, paddle drawn back and low, more the heavier the
  stroke (from its `speed`, and the charge for a hold); light strokes and dead balls barely move. There is nothing to gain or lose by
  pressing early, so the game is about which stroke to choose and where to stand, not about the timing of the press.
- Turn: the paddle shoulder always goes back (`coil_for` in `animator.cpp`), as much as the ball asks of the stance the player is walking
  to: a deep ball makes the forehand coil big, the paddle low behind the hip and the free arm point at the ball, then the hips unwind
  first, 0.12 s before contact; a deep backhand coils little and keeps the paddle in front. The forehand zone reaches into the backhand
  side when there is time (the harder the player hits, the further), so a far ball is walked round and pulled through from behind.
  (Footage: Calderano's pivot forehand, shoulders ~90 deg, hips 45-60 deg.)
- Stance: feet about 0.65 m apart, toes out 23 deg, trunk pitched 23 deg; the trunk leans with the acceleration of the run
  (atan(a / g)) and no foot is ever more than 1.3 m from the other, which is what keeps a lunge from becoming splits.
- Free arm: almost still. It rides the torso in front of the belly and only balances abrupt moves of the paddle arm and the torso with a
  small offset (forward as the paddle is drawn back, the other way through the stroke, a little outward on a hard twist). It never
  lifts: its excursion from the resting spot is capped (`kFreeRange` 0.20 m, tanh-limited; `kFreeRise` 0.06 m up) and its spring is
  slower than the body's (`kFreeOmega`), so a calm push barely moves it. Footage: hand 15-25 cm in front of the belly, within 5-10 cm of
  rest, at or below shoulder height; above the head only in rare long reaches, which are not modelled.
- Positioning once the stroke is known (`Rally::decided`, `Animator` `sure`): a bot always knows its next stroke, a person once the
  stroke is chosen, queued, swinging or held. From then on the player starts earlier (0.06 s less reaction in the reach model and the
  same in the walk to the ball), is a little faster, and places themselves for the stroke: more room (further back and further from the
  ball) for a heavy one, closer in for a dead ball.
- Idle groove (`behavior/groove.hpp`, one set of numbers per player): shoulders and hips turn against each other, the shoulders rise
  and fall while the hips slide to the same side, the knees give on every second beat, and a slow wander keeps the torso from standing
  straight. It fades while a stroke is committed. The head lags behind the torso (`Posture::head_roll/pitch`).
- Feet: the foot behind rolls onto its toes (heel lift), more when ready, backing up or lunging, the dominant foot a little more, the
  front foot stays flat; in the air the toes point down. A wide lunge lowers the hips (capped), shifts weight to the leading leg, leans
  the torso sideways and slightly back and opens the free arm.
- The body is bound by the rules (`Rally::run_speed`, `advance_speed`, `reaction`): the animated player never runs faster than the reach
  model allows nor starts before the reaction time, so a ball that cannot be reached is visibly not reached: the body arrives short, the
  paddle stops short and the stroke fails (a near-kneel for about 0.6 s after a whiff at a big stretch, `failed_`). A stroke that is
  already under way when the ball is late is swung with the arm only (`hurry`): no hip turn, free arm dropping.
- Far balls: the feet take more, shorter steps (0.42 m plus up to 0.30 m with urgency, the first step starts at a smaller error), the
  last one is the lunge; the torso turns further the more the ball was overreached (`reached_`), and the free arm swings back like a
  see-saw as the paddle arm extends.
- Free arm by situation (from footage), always small: a little back when the paddle arm reaches far, a little out at the side for a
  near-body backhand, pointing toward the ball in a deep coil. Hands never closer than 0.25 m, and the free hand never crosses the
  body's midline (the pelvis, not the character origin, in a lunge) when it is in front: the arms do not cross.
- Soft joint limits (`bounded` in `animator.cpp`): torso roll, yaw and pitch and the hips' yaw saturate smoothly (torso roll ±0.60 rad,
  torso yaw ±1.30 rad, pitch -0.20 to 1.05 rad, hips yaw ±0.90 rad) so nothing twists into a pose a person could not hold.
- Unbalanced or slowed: lower crouch, slower rise, lower running speed.
- Dead ball at the net: the player runs in, leans over the table and reaches.
- Stretch beyond reach: the paddle stops visibly short of the ball.

## 9. Decisions made reading the brief, worth checking

1. **Left/right** are the player's own sides (not the screen's), and `angle` strokes aim at that corner rather than "cross".
2. **Fairplay vs antigame**: the brief used the words for the same thing in places. Here fairplay is the clean/honest side (dead balls,
   push, curls), antigame the dirty side (killer, drop, a double with no hops), and "playing dirty against a bot" raises its grudge.
3. **Down + tap** is the safe block and **down + tap tap** is the dirty drop; both are dead balls.
4. **Plain double tap without hops before it** adds antigame; with hops it is a clean strong shot.
5. Chords are counted while the ball is near (1.05 s to the meeting point), not after the bounce.
6. Moves are not rolled: "chance of success" is how narrow the timing window is and how much the body is asked to cover.
7. The brief named strong twice (B and X): B is the strong stroke and X the light one, since the same message speaks of "strong or weak".
   The strong button's arrows give the curl and the rocket, the light button's arrows the slice and the counter. R1 is the malice button.
8. Tuning buttons (skin, tuned player and trait, step) keep working outside human mode only, because their buttons are strokes in it.
9. The extra `kChordGap` latency (0.16 s) makes a single tap slower than the old instant swing; players press earlier to compensate.

## 10. Where it lives

| What | Where |
| --- | --- |
| stroke table, `Chord`, `Dir`, `Aim`, `Window` | `include/t6club/game/moves.hpp` |
| reading the buttons, arrows and stick (`Pad`, `Key`) | `include/t6club/game/behavior/controller.hpp`, `source/game/behavior/controller.cpp`, `include/t6club/game/moves.hpp` |
| rally: commit, jump, meters, bot choice, reach, balance | `include/t6club/game/rally.hpp`, `source/game/rally.cpp` |
| body: hold tension, jump, tendency, lean over the table | `source/game/animator.cpp` |
| input wiring, logging of every stroke | `source/game/game.cpp`, `source/libretro/core.cpp` |

Every stroke is logged: `away drop | aggression 0.43 fairplay 0.38 antigame 0.52`.
