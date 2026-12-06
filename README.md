# codename-ping-pong-game
simple 3d pong for settopbox and tv's

Libretro core in C++23 (no exceptions, no RTTI, libc++ linked statically in the zig build) targeting GLES2 / Mali-400.

## Build and run

```sh
cmake --preset desktop && cmake --build --preset desktop
retroarch -L build_desktop/lib/t6club_libretro.so assets/t6club.toml
```

Cross build for the box (needs `vendor/zig`, downloaded on first configure):

```sh
cmake --preset libretro_armv7_neon_hf && cmake --build --preset libretro_armv7_neon_hf
```

The core ends up in `<build dir>/lib/`. Everything else is read at runtime from the directory of the content file, `assets/`:

```
assets/t6club.toml                content file: the options, who plays with which body and skin, and the ranges of Customize
assets/3d/models/body.glb         the one body (Kenney character-large): subdivided, reshaped per player at load and skinned to a runtime skeleton
assets/3d/shaders/                lit.*, blob.* (the soft decal of the Low shadows) and ui.* (the 2D pass): GLSL ES 1.00 compiled at context reset; the CASTER and RECEIVER variants of lit are the projected shadows
assets/3d/skins/                  PNG atlases, decoded to RGBA5551 at load (`skin_size(Quality)` caps the size: 256, 512 or 1024 keeps full resolution)
assets/2d/texts/fonts/             Manrope, three weights, rasterised at the target size
assets/2d/texts/i18n/              en-US.pot (the template, English) and the .po of every other language
assets/2d/texts/credits.txt        legal notices: sections split by a blank line, the first line of each is its title
```

The paths live in `include/t6club/assets/layout.hpp`. All code is in the namespace `T6` (`T6::game`, `T6::ui`, `T6::app`...).

## Content file

`assets/t6club.toml` reads a small part of TOML (tables, `[[person]]` arrays, `key = value` on one line, `#` comments; a key without a value is skipped, so the file can be sketched). Without the file everyone is the authored mesh, every trait 0, and no slider has a range.

```toml
[core.options]
t6club-player2=true            # false greys the 1P vs 2P card
t6club-multiplayer=true        # false greys the Multiplayer card
t6club-resolution="1280x720"
t6club-orientation="auto"      # auto | portrait | landscape | flip | portrait-flip | landscape-flip
# t6club-debug="title"         # opens straight on a screen

[[person]]                     # the first plays at home, the second away
name="May"
gender="female"                # picks the body's skin; `skin` may change it
skin="tank-feminine"
body-siluete=1.0               # silhouette | bust | gluteos | legs | arms (a trait left out is 0)
body-bust=0.35
outfit.pants="skirt"           # skirt | shorts

[limits.female]                # what Customize lets a slider reach: a trait needs both ends, else its slider is off and its value 0
body-bust-min=0.1
body-bust-max=1.5

[limits.sfx]                   # how hard a shoe must rub the floor (m/s) to squeak, and how hard for the loudest squeak
squeak-friction-min=0.3
squeak-friction-full=4.3
```

The mesh is subdivided once (Phong tessellation, so silhouettes round off) and further over the chest front (two to four more levels) and the seat (up to two) so a bust and seat can be round without densifying the whole body; each player is shaped from their own proportions at load, so tuning needs no rebuild. `home=` / `away=` pick a starting preset, then any trait overrides it for that player, in any line order:

Traits are unitless offsets where 0 is the authored mesh, positive goes to the feminine side and negative to the masculine one; there is no separate "sex" value, it is just which way the traits point. `silhouette` > 0: shoulders closer together, a slimmer waist and wider hips that flow into the thighs (every step narrows less than the last, so a waist never vanishes); < 0: broad shoulders, a thicker waist, narrower hips. `arms` > 0: thinner arms with a higher armpit; < 0: heavier arms. `bust` > 0: a teardrop that turns into a pear as it grows, mostly projection first and then a wider, rounder footprint, without widening the ribcage; < 0: a pectoral, a wide flat plate. `glutes` > 0: a low, round seat that flows into the back of the thigh (in profile) with a shallow fold under the inner part of each cheek that outlines the two from behind; past about 0.7 the growth goes to the hips and upper thighs and tapers toward the calf (`thigh_bulk`); < 0: the whole leg fills out evenly from hip to ankle (`leg_fill`). `legs`: thigh girth, thinner below 0. The scale has no ceiling (a value past 1 only gets more exaggerated, a menu is meant to limit it). The chest gets one more subdivision level each time the base doubles in width (2 to 4, one more for a pectoral), the seat one to three as it stands out further. The `feminine` preset is silhouette 0.6, bust 0.5, glutes 0.5, legs 0.5, arms 0.6; `masculine` is all 0, the mesh as authored. There is no separate feminine model.

Skins: `skater-masculine` and `tank-feminine` (green tank top, blonde hair, blue shorts, lipstick). The rest of the Kenney material (other bodies, FBX copies, animations, the other skins and their SVG sources, previews) lives in `extras/`, which the game never reads; move a skin back into `assets/Skins/` and add it to `include/t6club/game/skin.hpp` to use it.

## Graphics settings

`settings::Settings` (`include/t6club/settings/settings.hpp`) holds three options, saved as `key=value` lines (`settings::to_text` / `parse`; unknown keys or values keep the default, `name_of` / `next` / `previous` cycle the enums for a menu): `shadows=off|low|high` (the old `blob` and `projected` still load, as low and high), `models=low|medium|high`, `textures=low|medium|high`. They apply live: `assets::apply(content, settings)` re-decodes the skins and re-shapes both characters when their level changed, then `Renderer::apply(settings, content)` uploads what differs and switches the shadows.

Shadows: *Off* draws none and leaves the characters unshaded. *Low* bakes ambient occlusion into the characters (`assets::bake_occlusion`, in the `color` of every vertex, which `lit.vert` multiplies into the light: darker armpits, under the chin, the groin, under the bust, the glute cleft and every fold; skin never goes darker than about 0.6; it reads the simplified mesh at rest after every shaping, in time proportional to its vertices and edges, so the body sliders reshape it, and a mesh being dragged on a slider stays white until it rests) and adds one soft decal per character and for the ball (three draw calls, no depth writes; the ball's lands on the table when it is over it, and both fade with height). *High* keeps the occlusion and replaces the decals with shadows projected onto the floor: it flattens the characters, paddles, ball and table along the sun into a 512x512 RGBA texture (`CASTER` variant of `lit.vert`, additive blending so overlapping shapes still count once, no stencil and no depth needed), and the floor and the table top darken themselves from it (`RECEIVER` variant, two taps, a second channel holds the ball's shadow on the table); if the device cannot render to a texture `Renderer::shadows()` reports Low. Textures: the skin atlas decoded at 256 / 512 / 1024 (about 0.7 / 2.8 / 5.6 MB for both skins with mipmaps). Models: High is the full mesh (about 5.3k triangles masculine, 7.3k feminine preset); Medium caps the simplified character at 4000 triangles and Low at 2000 with fewer extra subdivision levels over bust and seat (`kModelBudgets` in `source/assets/asset_set.cpp`).

## Flow and menus

The core opens on the title of *The Tidy Tactical Table Tennis TV Club*: four white cards (Start, Customize, Options, Credits) over a quiet CPU vs CPU match that nobody can take over. Start offers, in a 2x2 grid like the title, 1P vs CPU, CPU vs CPU, 1P vs 2P and Multiplayer, always in their places: a card the core options `t6club-player2` or `t6club-multiplayer` switch off (or Multiplayer, while the frontend has no way to a match over the network, with a "Coming soon" line) is greyed, focus skips it and a click on it does nothing. A mode opens the Match setup, where two rows, each with its own round ‹ › buttons (tap them, or use the arrows), are chosen before Play and kept in the settings: the style (Realtime, where an early press waits for the ball, or Hardcore, for pads without anticipation, where a human who presses before the stroke could be played loses it: `Rally::set_strict`; Turn, where time slows while the stroke is chosen, is listed but Play only says it is not available yet) and the match length (best of 3, best of 5 or infinite); more rows will join them there. Customize has a tab per player (Player 2 is the CPU or the second player) and two sections, Body (feminine or masculine, three sliders: silhouette, bust and glutes) and Outfit (Bottom, skirt or shorts, for the feminine body; a shirt number from none to 99, not drawn yet; the clothes are coming), and a Rotate row, previewed live on the character; the choices last for the session. The feminine sliders run from +0.1 to +1.5 (step 0.05, hold to repeat; `Match::fit_to_menu` clamps a stored value into that band and Reset goes back to the preset); the masculine body is the authored mesh for now, so its sliders are greyed at 0. The character turns with the arrows held on Rotate, with L2 / R2 or the right stick (which also tilts) and with a drag beside the panel. The Controls window (Pause menu, during a match only) has four tabs, Remote, Touch, Joystick and Extra; the first three list every stroke in the same order and are written from `game/moves.hpp` and the controller: Remote (each chord as it is played, the arrow first: `↓ › A › A`), Touch (the pointer gestures of `game/gesture.hpp`) and Joystick (the plainest button for every stroke, found by pressing it through a `game::Controller`). Extra is what the joystick does besides strokes: the left stick is where you stand, the right stick the camera, L2 / R2 zoom, L1 jump, R1 the dirty stroke and START pause; menu keys are not listed. Options has three tabs: Graphics (shadows off, low, high; model and texture quality low, medium, high; stroke names on or off (the name of each stroke rises over the player where the ball was hit); bounce physics on or off: off skips the bust, glutes and skirt springs and leaves the soft joints without weight), Audio (music Classic or Rock and the master, music, effects and shoes volumes; the sound effects and the shoes play, the music is not in the game yet) and Language (the languages the game has, listed on the tab itself: choosing one applies it at once). They live in `settings::Settings`; the core saves them as `t6club-settings.txt` in the frontend's save directory and loads them at start: `App` takes the starting values in its constructor, `App::settings()` gives them and `App::settings_changed()` is true once after an edit, for the core to apply. Credits scrolls `assets/Credits.txt`. In a match the screen shows only a small score pill and a toast at game point and match point; START pauses (Resume, Camera, Look around, Controls, Options, Quit to title; left and right change the camera from any row) and the winner gets a Rematch / Menu card. In Customize and in the pause, Look around (its row or button, R3, the keyboard's C) fades the menu out and hands the camera over: arrows or a drag orbit, L1 / R1 zoom, and OK, Back or a click bring the menu back.

The menus read the pads of both ports: the arrows (or left stick) move, A, B or START confirm (Enter on a keyboard), X, Y, SELECT or Backspace go back (every sub-screen also has a visible Back button, for a pointer or a finger), L1 / R1 switch tabs, R3 or C looks around, and the mouse wheel scrolls the credits. START also pauses and resumes a match, but in any other menu it only confirms. A mouse or a finger works too: hovering moves the focus (only when the pointer really moves), a click is OK, a drag sets a slider, holding the ‹ › buttons of Rotate turns the character, a click on a tab does what it says, the key hints at the foot are only labels and the Back button is the one thing there to press, and a small ring shows where the pointer is. The layout follows the picture: a landscape design box of 1280x720 virtual pixels, a portrait one of 720x1280 and a square one of 960x960, stretched along the spare axis so nothing is letterboxed; in portrait the cards stack in two columns, Customize becomes a bottom sheet and the hints sit at the foot, all within 5% safe margins.

Menus are driven by either pad: arrows or left stick move, A or START confirms, B or Backspace goes back, L1 / R1 switch tabs (and the camera in the pause menu). Escape stays with RetroArch. While a menu is up the pads drive only the menu; in a match they drive the game (Home on port 0, Away on port 1 in 1P vs 2P).

The keys of `[core.options]` start with `t6club-` (an unknown one logs a warning) and are also the frontend's core options under the same names (`t6club-resolution`, `t6club-orientation`, `t6club-player2` and `t6club-multiplayer` as `enabled`/`disabled`, `t6club-debug` as `off` or a screen name), so a web page or a RetroArch config can set them. The content file only gives their defaults (the core advertises them first in each option's list once the file is read); a value chosen in the frontend wins. Two help while developing: `t6club-debug=<screen>` opens straight on `title`, `localmatch`, `customize`, `combos`, `options`, `credits`, `pause` or `finished` (the last two start a quick CPU match first; an unknown name logs a warning and opens the title), and `t6club-player2=false` greys 1P vs 2P in Local Match for a box with a single pad. The third is `t6club-resolution=WxH` (each side 320 to 1920: `1280x720` is the default, `1920x1080`, `720x1280` for a portrait screen, `800x800`); the frontend's option of the same name overrides it, and an invalid value stops the load with an error.

## Controls

Who plays is a `game::Lineup`: `one_vs_two()` (Home on pad port 0, Away on pad port 1), `one_vs_cpu()` (Home on port 0, the default) and `cpu_vs_cpu()` (a preview: nobody can take over). Both humans play exactly the same way, each from their own RetroPad; the keyboard is port 0. Two ways to play share a pad. **Remote**: A is the action button (tap, double, triple or hold, with the arrow held with it choosing the stroke; starting it early costs nothing, and a chord never waits for another tap past the moment the ball could still be hit well: a late tap plays at once, a late double becomes a push) and the D-pad is the four arrows. **Joystick**: the same, plus B strong (hold to wind up, release to play; left/right curl, up rocket), X light (left/right slice, up counter), Y block, R1 malice (held with a stroke it makes it the dirty one: killer, drop, or the nasty pest block), L1 jump (held it keeps hopping), the left stick the tendency (where you want to stand). The right stick of port 0 is the camera in the free style, L2 / R2 bring it closer / further. The camera style (`game::CameraStyle`: broadcast, behind, side, court, free, first person, overhead) is chosen with `Game::set_camera` or in the pause menu; the others glide to their pose. First person is the Home player's eyes, looking down the table with a gentle pull toward the ball; overhead is above and behind Home, slowly following the ball. `Game::set_aspect` (the core calls it whenever the picture's size is known) makes every style keep the table and both players in frame at any shape, backing off or, in first person, widening the lens. The score follows the ITTF rules in `game/score.hpp` (11 points win by 2, serve every 2 points and every point from 10-10, best of 3 by default, see [docs/table-tennis-rules.md](docs/table-tennis-rules.md)); `Game::pause()` / `resume()` stop the match but not the camera. The full design is in [GDD.md](GDD.md).

Tuning scene (a CPU vs CPU match from Local Match only, since these use the pad buttons a human plays with): the D-pad / left stick orbit and tilt, B cycles the away skin, the keyboard key H the home skin, SELECT puts the visitor's skirt on or off, L3 / R3 (or the keyboard keys C / V) lower / raise the aggression of the player being tuned by 0.1 and pin it there. Live body tuning: X switches the player, Y the trait, L1 / R1 lower / raise it by 0.05. For everyday body editing use Customize in the main menu.

In that tuning scene the keyboard keys `1` / `2` also frame the home / away player, with `Q` / `W` (silhouette), `A` / `S` (bust), `Z` / `X` (glutes) and `,` / `.` (arms) moving a trait by 0.05 a step; the menu's Customize screen is the same thing with a panel. (`E` is avoided: RetroArch uses it for slow motion.)
Core option `t6club-resolution`: 1280x720 (default), 1920x1080, 960x540, 640x360, 720x1280, 1080x1920, 800x800 (the content file's `t6club-resolution` sets the default; the advertised maximum is 1920x1920 so a portrait picture fits).

Core option `t6club-orientation` (the content file's `t6club-orientation` sets the default): `auto` (default) lays the menus and the camera out for the shape of the frame, always upright. `portrait` or `landscape` force that layout and, when the frame has the other shape (portrait on 1280x720, landscape on 720x1280), turn the whole picture a quarter turn counter-clockwise into it, so the top of the layout is on the left of the frame: turn the TV clockwise and it stands upright. `flip` is `auto` upside down, and `portrait-flip` and `landscape-flip` add a half turn to their own: in a frame of the same shape the picture is upside down, in one of the other shape it is turned clockwise instead (the top lands on the right). The renderer does it in the projections (scene and 2D pass, scissors included) and the core turns the pointer back, so there is no extra pass; the game and the menus only see the layout's size.

## Mouse and touch

A mouse or a finger plays Home in a match (the pad still works, and Away on port 1 in 1P vs 2P): the core reads `RETRO_DEVICE_POINTER` (a touch screen, or the desktop mouse as RetroArch gives it) and falls back to `RETRO_DEVICE_MOUSE`. `game/gesture.hpp` turns it into the pad presses the same controller reads; menus ignore the gestures. Every threshold is a constant in that header (drags are measured against the screen's shorter side).

| Gesture | Stroke |
| --- | --- |
| click | push (one tap) |
| click, click | snap (two taps) |
| click, click, click | killer (three taps) |
| press and hold, then let go | power (the longer the hold, the stronger, from about 0.4 s) |
| drag down | block |
| drag down, then click | drop |
| drag up | counter |
| drag up, then click | rocket |
| drag left / right | angle left / right |
| drag left / right, then click | curl left / right |

Left and right are the player's own. A stroke is sent a moment after the pointer lets go (0.25 s), because a click that follows decides which stroke it is.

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
include/t6club/     every header of the game, mirroring source/ (include path root: #include "t6club/game/match.hpp"); include/dopo/netplay.h is the dopo frontend's own copy
  base/             math, Result
  game/             rules and state: Match, Court, Body, Skin, Proportions, Input, Scene, Game, orbit camera
  assets/           GLB / PNG / manifest loading, subdivision, body shaping, procedural table
  render/           GLES2 function table and Renderer
  audio/            procedural sound effects: modal impacts, the sneaker squeak by footwork, menu cues; Mixer with Master / Effects / Shoes buses (no samples, no heap while rendering)
  ui/               draw list, type, widgets and spatial navigation (no GL, no game)
  app/              the application flow: screens as plain data and free functions, on top of ui, game and assets
source/
  game/  assets/  render/  audio/  ui/  app/
  libretro/         the retro_* adapter, the only place that knows everything
assets/             runtime data (see above)
```

Dependencies: `game` and `base` include nothing from `assets`, `render` or `libretro`; `assets` and `render` may use `game` and `base`; `audio` depends on nothing but the standard library (`libretro` feeds it); `ui` depends on nothing but `base`; `app` may use `ui`, `game` and `assets`; `libretro` ties them together (reads the pads, calls `app::frame`, draws, and turns what `game::Rally` reports (strokes, `bounces()`) and how hard a player's shoe rubs the floor (`Game::friction`, from the dragged and lunging steps of `game::Footwork`, drives `audio::Stepper`'s squeak) and the interface's `app::Cue`s into sound, 735 frames of 44.1 kHz stereo per video frame). Small headers with no `.cpp` (math, body, skin, court) live only in `include/`.

## Languages

Every label goes through `i18n::tr`, which the text layer (`ui::Typography` and `ui::DrawList`) calls itself, so a screen only writes English. The msgids are the English texts. The languages are the gettext files of `assets/i18n` (`en-US.pot` is the template and English at once, `pt-BR.po` is Portuguese): `i18n::Catalog` parses a file (msgid / msgstr, multi-line strings, escapes, comments, the header with `Language-Name`; fuzzy and empty entries fall back to the msgid), `i18n::Languages` holds the ones listed in the table of `source/i18n/languages.cpp`, and a text made of parts is a msgid with `{0}`, `{1}` that `i18n::format` fills. To add a language: write `assets/i18n/xx-XX.po` and add a row to that table. Options › Language lists them; the first run asks (starting on the frontend's own language) and the choice is saved with the other settings as `language=`.

## Match over the network

Start → Multiplayer opens when the frontend answers the lobby call of `include/dopo/netplay.h` (the dopo frontend, desktop and web): the game then makes rooms itself. Any other frontend (RetroArch) does not: the screen says that matches are made in its Netplay menu, and once a session is up (hosted with `-H` or joined with `-C`, or from the menu) Multiplayer opens straight on the match room, the host choosing the match and the guest marking ready, as with rooms. `Create room` opens a small screen with a Server row before the room is made (Off, SAO PAULO, NEW YORK, MADRID, SINGAPORE: the lobby's relays, Sao Paulo to start); in the browser, which never uses a relay, it reads WEB and cannot be changed.

- **Rooms.** `Create room` hosts through `POST_LOBBY` (listed, two players); `Find a room` reads the lobby's JSON (`app::parse_lobby`), keeps the rooms whose `core_name` is "T6 Club" and lists them as one line each (the host's name, then where it is played from and `players/limit`: the relay's city like `SAO PAULO`, the host's country, or `WEB` for a room of the browser, which has no relay), greying the full ones, those with a password and those of another version; a small Refresh button sits over the list. A room through a relay is joined at the relay's address (`mitm_ip`, `mitm_port`, `mitm_session`). It joins through `CONNECT`; a room that cannot be reached sends the player back with a notice. The player's name is the frontend's username (`GET_USERNAME`).
- **Room.** The host sees ‹ › on the style and length rows and a Start button that waits for a ready guest; the guest sees the same rows read-only and a Ready toggle. Hello and roster carry the name and the look (skin, shape traits, skirt, number), so each side draws the other's character as they made it. Texts never travel: only names, so each player reads the game in their own language.
- **Match.** No lockstep and no shared simulation: each machine plays its own player as Home (so the mouse, the finger and the pad all work, and the camera is behind you) and sees the other one as Away; positions are mirrored (a half turn about the vertical axis). The ball belongs to whoever is defending, which is how `Rally` was always written ("the physics belongs to whoever just defended"). When the defender strikes, `Rally` puts a `HitReport` aside: the move and its quality, where the ball was struck, where it will bounce on the other half, the flight time and the spin, with no velocity and no state. The other machine solves the parabola itself (`aim_velocity`) and flies it on by the measured latency, so the bounce lands on the same spot whatever the machine, and the next stroke starts a new trajectory from wherever the ball is then. A swing is reported when it starts so the paddle moves on both screens, and a point is reported by the defender (a ball a remote player did not return waits two seconds, `kRemoteGrace`, for their stroke or their point). The serve belongs to the server; the host serves first.
- **Wire.** `libretro::RoomsNet` over the netpacket interface (protocol `t6club-2`, reliable and ordered): integers only, little-endian and fixed point (millimetres, milliseconds, tenths of a radian a second, a byte for a share), so no float of one machine's format is ever read by another's. Ping and pong every half second give the latency and the silence timeout (8 s ends the match with "The other player left").
- **After the match.** "Back to the room" returns both sides to the room, with everybody not ready.
- **Trying it.** `t6club-debug=multiplayer|browse|room|guest` opens the screens over `DemoNet`, a scripted stand-in with made-up rooms and players, which needs no frontend.
