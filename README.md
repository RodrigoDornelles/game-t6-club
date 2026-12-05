# codename-ping-pong-game
simple 3d pong for settopbox and tv's

Libretro core in C++23 (no exceptions, no RTTI, libc++ linked statically in the zig build) targeting GLES2 / Mali-400.

## Build and run

```sh
cmake --preset desktop && cmake --build --preset desktop
retroarch -L build_desktop/lib/pingping_libretro.so assets/pingpong.txt
```

Cross build for the box (needs `vendor/zig`, downloaded on first configure):

```sh
cmake --preset libretro_armv7_neon_hf && cmake --build --preset libretro_armv7_neon_hf
```

The core ends up in `<build dir>/lib/`. Everything else is read at runtime from the directory of the content file, `assets/`:

```
assets/pingpong.txt    content file: who plays with which body and skin
assets/shaders/        lit.vert, lit.frag (GLSL ES 1.00, compiled at context reset)
assets/body.glb        the one body (Kenney character-large): subdivided, reshaped per player at load and skinned to a runtime skeleton
assets/shaders/ui.*    the 2D pass (menus, score pill)
assets/Fonts/          Manrope, three weights, rasterised at the target size
assets/Credits.txt     legal notices: sections split by a blank line, the first line of each is its title
assets/Skins/          PNG atlases, decoded to RGBA5551 at load (kSkinSize caps the size, 1024 keeps full resolution)
```

## Content file

```
home=masculine
home.skin=skater-masculine
away=feminine
away.skin=skater-feminine
```

The mesh is subdivided once (Phong tessellation, so silhouettes round off) and further over the chest front (two to four more levels) and the seat (up to two) so a bust and seat can be round without densifying the whole body; each player is shaped from their own proportions at load, so tuning needs no rebuild. `home=` / `away=` pick a starting preset, then any trait overrides it for that player, in any line order:

```
away.silhouette=0.6
away.bust=0.6
away.skirt=on
home.silhouette=-0.5
```

Traits are unitless offsets where 0 is the authored mesh, positive goes to the feminine side and negative to the masculine one; there is no separate "sex" value, it is just which way the traits point. `silhouette` > 0: shoulders closer together, a slimmer waist and wider hips that flow into the thighs (every step narrows less than the last, so a waist never vanishes); < 0: broad shoulders, a thicker waist, narrower hips. `arms` > 0: thinner arms with a higher armpit; < 0: heavier arms. `bust` > 0: a teardrop that turns into a pear as it grows, mostly projection first and then a wider, rounder footprint, without widening the ribcage; < 0: a pectoral, a wide flat plate. `glutes` > 0: a low, round seat that flows into the back of the thigh (in profile) with a shallow fold under the inner part of each cheek that outlines the two from behind; past about 0.7 the growth goes to the hips and upper thighs and tapers toward the calf (`thigh_bulk`); < 0: the whole leg fills out evenly from hip to ankle (`leg_fill`). `legs`: thigh girth, thinner below 0. The scale has no ceiling (a value past 1 only gets more exaggerated, a menu is meant to limit it). The chest gets one more subdivision level each time the base doubles in width (2 to 4, one more for a pectoral), the seat one to three as it stands out further. The `feminine` preset is silhouette 0.6, bust 0.5, glutes 0.5, legs 0.5, arms 0.6; `masculine` is all 0, the mesh as authored. There is no separate feminine model.

Skins: `skater-masculine` and `tank-feminine` (green tank top, blonde hair, blue shorts, lipstick). The rest of the Kenney material (other bodies, FBX copies, animations, the other skins and their SVG sources, previews) lives in `extras/`, which the game never reads; move a skin back into `assets/Skins/` and add it to `include/game/skin.hpp` to use it.

## Flow and menus

The core opens on the title of *The Tidy Tactical Table Tennis Club*: four white cards (Local Match, Customize, Combos, Credits) over a quiet CPU vs CPU match that nobody can take over. Local Match offers 1P vs 2P, 1P vs CPU and CPU vs CPU, and best of 3 or 5. Customize has a tab per player (Player 2 is the CPU or the second player): feminine or masculine body, the skirt (feminine only) and three sliders, silhouette, bust and glutes (range ±1.5, step 0.05, hold to repeat), previewed live on the character; the choices last for the session. Combos lists every stroke of `game/moves.hpp` for the remote and for the joystick, Credits scrolls `assets/Credits.txt`. In a match the screen shows only a small score pill and a toast at game point and match point; START pauses (Resume, Camera, Combos, Quit to title) and the winner gets a Rematch / Menu card.

Menus are driven by either pad: arrows or left stick move, A or START confirms, B or Backspace goes back, L1 / R1 switch tabs (and the camera in the pause menu). Escape stays with RetroArch. While a menu is up the pads drive only the menu; in a match they drive the game (Home on port 0, Away on port 1 in 1P vs 2P).

Two keys of `pingpong.txt` help while developing: `t6club-debug=<screen>` opens straight on `title`, `localmatch`, `customize`, `combos`, `credits`, `pause` or `finished` (the last two start a quick CPU match first; an unknown name logs a warning and opens the title), and `tc6-player2=disabled` hides 1P vs 2P from Local Match for a box with a single pad.

## Controls

Who plays is a `game::Lineup`: `one_vs_two()` (Home on pad port 0, Away on pad port 1), `one_vs_cpu()` (Home on port 0, the default) and `cpu_vs_cpu()` (a preview: nobody can take over). Both humans play exactly the same way, each from their own RetroPad; the keyboard is port 0. Two ways to play share a pad. **Remote**: A is the action button (tap, double, triple or hold, with the arrow held with it choosing the stroke; starting it early costs nothing) and the D-pad is the four arrows. **Joystick**: the same, plus B strong (hold to wind up, release to play; left/right curl, up rocket), X light (left/right slice, up counter), Y block, R1 malice (held with a stroke it makes it the dirty one: killer, drop, or the nasty pest block), L1 jump (held it keeps hopping), the left stick the tendency (where you want to stand). The right stick of port 0 is the camera in the free style, L2 / R2 bring it closer / further. The camera style (`game::CameraStyle`: broadcast, behind, side, court, free) is chosen with `Game::set_camera`; the others glide to their pose. The score follows the ITTF rules in `game/score.hpp` (11 points win by 2, serve every 2 points and every point from 10-10, best of 3 by default, see [docs/table-tennis-rules.md](docs/table-tennis-rules.md)); `Game::pause()` / `resume()` stop the match but not the camera. The full design is in [GDD.md](GDD.md).

Tuning scene (a CPU vs CPU match from Local Match only, since these use the pad buttons a human plays with): the D-pad / left stick orbit and tilt, B cycles the away skin, the keyboard key H the home skin, SELECT puts the visitor's skirt on or off, L3 / R3 (or the keyboard keys C / V) lower / raise the aggression of the player being tuned by 0.1 and pin it there. Live body tuning: X switches the player, Y the trait, L1 / R1 lower / raise it by 0.05. For everyday body editing use Customize in the main menu.

In that tuning scene the keyboard keys `1` / `2` also frame the home / away player, with `Q` / `W` (silhouette), `A` / `S` (bust), `Z` / `X` (glutes) and `,` / `.` (arms) moving a trait by 0.05 a step; the menu's Customize screen is the same thing with a panel. (`E` is avoided: RetroArch uses it for slow motion.)
Core option `pingping_resolution`: 1280x720 (default), 1920x1080, 960x540, 640x360.

## Attack timing

Nobody is struck automatically any more. A swing (`Rally::attack`, the A button for a human, the bot's own decision otherwise) takes `kSwingTime` = 0.32 s and ends wherever the ball is by then: within 0.04 s of the ideal moment the shot is perfect, within 0.09 s good (a little off target, less spin), within 0.15 s poor (a floaty lob, a low shot that dies in the net, or one that flies long), anything else is a whiff. A ball that gets past uncontested can hit the player's body (they flinch, the point ends). Shots are also checked against the net and the table, so a poor one can really be a fault. Bots press at the right moment: errors are not rolled, they come from the body. `Rally::reach_stretch` models the receiver (recovering toward the middle after its own shot, a reaction delay, a ceiling running speed, a comfortable arm reach): whatever the legs cannot cover is a stretch, and a stretch beyond comfort, or a ball that ends up on top of the body, degrades the contact (good, poor, whiff; the paddle visibly stops short). A long lunge costs balance (`Rally::balance`), which slows the next reaction and run, and the player stays crouched and rises only slowly. Shot power widens the target, so hard shots are what beat a player. The point scripted to end is still forced. While waiting the player gets more side-on and loaded the closer the ball comes; if it arrives with less than a swing's time left and nobody pressed, they drop straight into the lateral block stance. The split-step hop is timed to the opponent's swing. Each contact is logged (`home perfect`, `away whiff`, ...).

## Temperament and motion rules

Every player has an aggression (0..1). Bots get a personality that drifts a little after each point and pulls back toward it; `game/behavior/temperament.hpp` turns it, together with how close the player stands to the table and how tired they are, into a `Style` through a declarative rule table (one line per field: a base plus a weight per factor): stance width, hop chance and height, how far it advances, crouch, how early the ball is met, shot power and spin. A bot is also reactive: a weak or floaty ball from the opponent (poor contact, backspin) raises its aggression for that shot, a hard fast one lowers it. An aggressive bot swings earlier with a longer wind-up, hits faster and with more spin, takes the ball closer to the table and opens its legs wider when it is close; a calm one backs off and stays the plain stance, and when both are far from the table nobody opens the legs much. Hops are rolled per opponent shot with that chance.

Smoothness: every value that reaches the skeleton (hand, paddle orientation, elbow, torso and hip angles, arm stretch, free hand, gaze) goes through `behavior/damped.hpp`, an exact critically damped spring, so a target can jump without the motion showing it (the second difference of the torso angles dropped about tenfold). The stroke clock runs ahead by the spring's lag so contact still happens on time.

## Scene

A scripted rally plays on its own (`game/rally.cpp`). Every shot has a spin (topspin: fast, dips, kicks forward; backspin: slow, floats, dies on the table; sidespin: curves in the air) and a direction (cross, parallel, inside-out), launched with an aim solver so that drag, Magnus force and the table's friction bounce still land it on the intended spot. Points end after a set number of shots with one the receiving bot cannot return (or after a fault, a whiff or a body hit), then both players rest. It stands in for the real physics, which will belong to whoever just defended.

Both players are procedurally animated (`game/animator.cpp`, `game/pose.cpp`): no clips, everything derives from the ball. The head follows the ball, the torso leans and rolls toward it as it approaches, the body runs to the meeting point and replants its feet with steps, and every stroke (forehand or backhand, one style per spin, in `game/behavior/stroke.cpp`) is a function of the time to contact: slow load, explosive acceleration, follow-through, recovery. Movement (`game/behavior/footwork.cpp`): sideways steps with the trailing foot dragged, short quick steps backwards, a high marching step forwards. The torso leans sideways and forward by however much the ball is out of the arm's reach, the pelvis is held within what the legs can span (so the push leg straightens in a lunge), and bust and glutes are spring-driven soft tissue (`behavior/jiggle.hpp`, amplitude follows the bust/hips proportions); under a skirt the glutes are softer (lower frequency, bigger swing), and the skirt (`behavior/skirt.cpp`) is sized from the same formulas as the body: hip width (`hip_span`), how far the seat stands out (`cheek_projection`), the thigh girth (`thigh_growth`), and its back follows the cheeks' own motion; `behavior/strand.hpp` is a ready Verlet strand for a ponytail or long hair. `game/behavior/stamina.hpp` drives breathing: effort from strokes and running makes the player pant harder and, between points, bend over with the paddle hand on the thigh. The paddle is placed from the hand, not the other way round: the right hand turns until its knuckle line is the handle axis, the index finger and thumb close around it, and the blade is positioned from where the palm ended up. Arms and legs are two-bone IK, the pose is a set of deltas in the character's own space so it does not depend on how the bones were oriented. Skinning runs in the vertex shader (`lit.vert`, `SKINNED` variant, up to 48 joints as 3 vec4 each, 4 weights per vertex); props without a pose use the plain variant.

## Layout

```
include/            every header, mirroring source/ (include path root: #include "game/match.hpp")
  base/             math, Result
  game/             rules and state: Match, Court, Body, Skin, Proportions, Input, Scene, Game, orbit camera
  assets/           GLB / PNG / manifest loading, subdivision, body shaping, procedural table
  render/           GLES2 function table and Renderer
  ui/               draw list, type, widgets and spatial navigation (no GL, no game)
  app/              the application flow: screens as plain data and free functions, on top of ui, game and assets
source/
  game/  assets/  render/  ui/  app/
  libretro/         the retro_* adapter, the only place that knows everything
assets/             runtime data (see above)
```

Dependencies: `game` and `base` include nothing from `assets`, `render` or `libretro`; `assets` and `render` may use `game` and `base`; `ui` depends on nothing but `base`; `app` may use `ui`, `game` and `assets`; `libretro` ties them together (reads the pads, calls `app::frame`, draws). Small headers with no `.cpp` (math, body, skin, court) live only in `include/`.
