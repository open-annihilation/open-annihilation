# Adding a game

What a new game writes to run on this engine, and what it does not write. The
example is the fixture, [`src/app/tests/fixture-game`](../../src/app/tests/fixture-game/README.md):
a made-up game of a few hundred lines that holds nothing but the seams, which
the test `fixture-game` plays. Read its files beside this page.

A game is a **render profile** (the rules its pictures are drawn by),
**readers** (what turns its files into the engine's records), a **planner**
(what writes a frame's draws), and the few functions through which the shell,
the camera and the OA layer ask it for facts. The window, the renderers, the
camera, Settings, the Library, the cursor's drawing and the radar's placing
are the engine's. When a game seems to need its own copy of one of those, the
seam is missing something: extend the seam, with the difference between the
games as a parameter.

Every seam is a struct of function pointers and a `context`, as
[conventions.md](conventions.md#seams-between-modules) describes. A null
member means what its comment in the header says.

## 1. Register the start

```cmake
oa_add_game_start(fixture LIBRARY oa-app-tests-fixture-game
  START oa::fixture_game::fixture_game_start HEADER oa/app/tests_fixture_game/start.hpp
  UNIT_LIMITS oa::fixture_game::fixture_unit_limits)
```

[`cmake/OaGameStarts.cmake`](../../cmake/OaGameStarts.cmake) writes the table of
games from these calls, and `--game fixture` then calls the start with
`GameStartFacts`: the command line's words, the preferences file, the renderer
chosen, the input file and the frame limit. Register before `src/app/games` is
added. The module needs a row in `tools/layout/tiers.txt`.

A start refuses the words it cannot honour (`first_refused_word`,
[`start.cpp`](../../src/app/tests/fixture-game/src/start.cpp)). The program has already taken out the renderer's words, which
the game finds in `GameStartFacts::battle_renderer`.

That is all a game needs to run when `--game` names it. The fixture stops here:
it has no files to find.

To be looked for on the player's disk, offered in the picker and remembered as
the game played last, a game also needs its place in the one list of games:

- a `GameIdentity` record and a `GameId` in
  [`identity.hpp`](../../src/platform/preferences/include/oa/platform/preferences/identity.hpp).
  The record holds its ids, its preference keys, its folder, the words the
  Library and the switch show for it, and how Core Prime lists its recordings
  (`RecordingList`). The start, the switch, the Library, the replay list, the
  setup and the preferences take the games and their number from there, and ask
  none of them which game it is.
- a row in `game_locate.cpp` and a `RunRow` in the run of the games, both in
  [`src/app/startup`](../../src/app/startup/README.md): the functions that find,
  copy and start it. `GameId` is the index of both.
- a card in the picker.

## 2. Give the shell its hooks

`oa::app::GameSession` runs a game through `GameHooks`: `create`,
`receive_input`, `step`, `produce_frame` and `shutdown`. `Session::hooks` in
[`session.cpp`](../../src/app/tests/fixture-game/src/session.cpp) fills them.

- `create` reads the settings, makes the game's records and opens the window.
- `receive_input` takes every waiting event and returns false to end the run.
- `step` moves the game on, and `produce_frame` draws and presents a frame.
- `shutdown` gives everything back. The shell does not call it for a `create`
  that throws, so the fixture calls it itself there.

## 3. Open the window

`FramePolicy::window_start` works out the size and place, and
`GameWindow::open` makes the window and, through the `RendererHost`, its
renderer. A game calls no SDL function that makes either. `GameWindow::poll`
reads events, and `place_points` puts their points in the game's frame.

The setup, Choose a game and each game share one window on the screen
([`kept_window.hpp`](../../src/app/shell/include/oa/app/shell/kept_window.hpp)).
The part that ends calls `keep_window`, if it likes with a picture for the
wait. `GameWindow::close` then leaves the window open and the next
`GameWindow::open` takes it over. So a game ends SDL with `quit_sdl`, never
with `SDL_Quit`. It names what it still holds of SDL: the video, or nothing when
it gave its own subsystems back first, as Kingdoms does because another part may
still use some. It calls `redraw_wait` while it loads, and presents its first
own frame when its first screen is ready.

A game that shows a frame it drew itself uploads it to a `TiledTexture` and
hands it to `draw_presented_frame` (`Session::present`).

For scripted input, `read_input_steps` reads the file `--input-events` names
and `ScriptedDevices::push` sends its events through SDL's queue, so a check
takes the way a player's mouse takes
([`src/app/automation`](../../src/app/automation/README.md)).

## 4. Read the game's files

A reader turns bytes into the engine's records. Look in `src/formats` first:
one reader understands every version of a format, and the game says which it
accepts. The fixture makes the bytes of a 3DO model and reads them with
`load_3do`, as a game with files does.

## 5. Fill the render profile

`GameRenderProfile` holds what differs between games' pictures. What belongs in
it, and what each member means, is in the
[scene README](../../src/present/scene/README.md). [`profile.cpp`](../../src/app/tests/fixture-game/src/profile.cpp) fills:

| Member | In the fixture |
|---|---|
| `colours` | one palette of 256 colours, and a shade table that changes nothing |
| `team_sequence` | the texture named `Emblem` with two pictures is a team's |
| `terrain` | a `TerrainSource`: 40 by 32 cells of three pictures, and a hill |
| `minimap` | a `MinimapSource`: two pixels to a cell |
| `cursors` | a `CursorSet` of one arrow |
| `model` | which palette index a texture leaves out |

It then binds the model once for the match: a `MeshFace` for each primitive,
with its colour or its pictures, sorted by `classify_texture_binding`.

## 6. Plan the frame

The planner writes a `scene::Frame` from the state of the game: the part of the
map shown, and the draws from the first to the last. `fixture_plan_frame` in
[`planner.cpp`](../../src/app/tests/fixture-game/src/planner.cpp) writes three models, four lines and a particle.

Give a line its two ends in the world and a particle its `spatial_particles`
entry. Without them the turned view leaves it out. A model's points run north,
against the map's rows.

The planner never asks which renderer draws. The same frame goes to all.

## 7. Draw it

- **Software** is the game's own rasteriser, on its own pixels, since that is
  where the original games differ most. The fixture's is [`replay.cpp`](../../src/app/tests/fixture-game/src/replay.cpp). It
  copies with `oa-present-drawing` and draws models with `draw_mesh` of
  `oa-present-model-pipeline`; only the walk over the draws is its own.
- **Hardware 2D** shows the same picture through the window's renderer.
- **Full 3D, turned,** is drawn from the frame and the profile by
  `BattleRendererChoice::live`: ask `ready`, then `prepare` with the camera's
  pose, then `draw` (`Session::draw_turned`). When it cannot draw, call
  `BattleCamera::refuse_turn` and draw the unturned view.
- **Full 3D from above** is drawn by a [`BattleCard`](../../src/app/battle-card/README.md).
  Open it on the window's renderer, give it the frame, the profile, the camera
  and the samples to a pixel in a `CardView`, and show its picture or read it
  back (`Session::draw_on_card`). When it cannot draw, draw with Software.
  Close it before the renderer goes.

The cursor is drawn by `paint_cursor` from the game's `CursorSet`, and
`place_radar_picture` fits the minimap to the panel and calls the game's
scaling step.

## 8. Adapt the camera

`BattleCamera` answers every camera input. The game gives it a `CameraAdapter`:
where the battlefield lies in the frame, the size of the map, the ground's
height, the scroll speed and the view a battle starts with
([battle-camera.md](battle-camera.md)). Then, each frame:

1. hand it the settings (`configure`) and whether a turned view can be drawn
   (`use_renderer`);
2. offer it each event the layer did not take: `take_drag`, `take_middle_pan`,
   `take_wheel` (`Session::take_match`);
3. call `ease_zoom`, `scroll` and `follow`, and before drawing `settle`;
4. read `view_camera`, `zoom` and `turned`.

## 9. Fill the game surface

`GameSurface` is what the OA layer asks a game
([game-surface.md](game-surface.md)). `Session::surface` fills the least that
gives a player Settings and the Library on the front end and Settings in a
match:

- `place`, `screen`, `front_picture_size`, `front_buttons_shown` and
  `front_button_places` for the front end;
- `match_loaded`, `match_layout`, `game_menu_shown`, `pause` and
  `match_button_place` for a match.

The game hands each event to `OaLayer::take_input` first and runs what comes
back. On the front end it also hands them to `front_buttons`, and opens the
screen they answer with.

`EngineServices` is the engine's record, not the game's. A game binds it:
`bind_window_services` for the window, its renderer, the gamma, the pointer,
touch and text input, with a `LayerWindow` that says how the window stands now;
`bind_settings_services` for Settings, with a `SettingsHost` that says where
the settings and the preferences are kept; and `bind_library_services` for the
Library. On the front end the layer then draws in the window with
`OaLayer::present`, after the frame and before the cursor (`Session::present`).

The Library lists what `Session::fill_library` gathers from shared code:
`library_games` for the Games section and `fill_library_packages` for the
player's packages. A game that is not one of the four on Games gives its name
in `LibraryFacts::unlisted_name`, and Games shows it above them as the one
being played.

## 10. Check it

Play the real program with `--input-events` and `--snapshot` under SDL's dummy
drivers, as [`check_fixture_game.py`](../../src/app/tests/fixture-game/tests/check_fixture_game.py) does. Take the expected places and
colours from the game's own files, and require something of each renderer that a
fall back to another would not have. How to register a test and what it may use
is in [testing.md](testing.md).
