# The fixture: a third game made of nothing but the seams

Two teams' towers on a made-up map, drawn and played through the code every
game shares. It is here to show that a game needs no more than that code's
seams give, and to fail when a change makes the shared code depend on one of
the shipped games. It is no game to play, and it reads no game data: its
colours, ground, cursor and model are made as it starts.

Only a build with tests holds it. The top `CMakeLists.txt` adds this folder
under `BUILD_TESTING`, so a release has neither the code nor the word `fixture`
for `--game`. The program does not know it: no file outside this folder names
it but that one, `tools/layout/tiers.txt` and the documents.

[Adding a game](../../../../docs/development/adding-a-game.md) walks through
it as the example.

## Files

| File | What it holds |
|---|---|
| `src/start.cpp` | `fixture_game_start`, the function `--game fixture` runs |
| `src/session.cpp` | the window, the player's input, the camera's and the layer's records, and each frame |
| `src/profile.cpp` | the render profile with its terrain, minimap and cursors, and the model as the shared code draws it |
| `src/planner.cpp` | a frame's draws |
| `src/replay.cpp` | the fixture's own rasteriser, on 32-bit pixels |
| `src/assets.cpp` | the generated art, and the bytes of the one 3DO model |
| `tests/check_fixture_game.py` | the test `fixture-game` |

## The test

`fixture-game` runs the real program with `--game fixture` under SDL's dummy
drivers and gives it a mouse and keys through `--input-events`. It needs no
installed game and takes about ten seconds. It checks the front end and its
two OA buttons, the battle in Software and Hardware 2D, the zoom, the cursor,
the radar, Settings and a change of Interface size. The expected places and
colours come from the map and the art, and the match's first frame is pinned as
well.

Full 3D from above is held to Software's frame by the
[fidelity thresholds](../../../../docs/kingdoms/rendering.md#fidelity-thresholds),
plain and at Enhanced anti-aliasing 2x, and its plain frame is pinned: it is
Software's, pixel for pixel. The turned view is checked plain and at 2x. In the
Library the check wants the fixture named as the game being played and no other,
an installed key layout listed, and letters typed into the search to narrow the
list, through the system's text input.

The last frame of a run with `--frames` also writes a few lines that start with
`fixture:`: the place, the renderer, the zoom and the turn, what the battle was
drawn from and by what, the layer's top screen, what the Library holds, whether
the system's text input is on, and how often each rule of the profile was read.

On a machine without a graphics device the turned view is drawn by the
processor, which only a build with the self-checks can do. The line then ends
in `by the processor`.

## The seams it uses

These are all the headers of the engine it includes.

| Seam | Headers |
|---|---|
| Start and run | `oa/app/shell/game_starts.hpp`, `oa/app/shell/game_hooks.hpp` |
| Window and renderer | `oa/app/shell/game_window.hpp`, `oa/app/shell/render_host.hpp`, `oa/app/shell/frame_policy.hpp`, `oa/app/shell/full_screen.hpp`, `oa/app/shell/screen_size.hpp`, `oa/app/shell/window_surface.hpp`, `oa/app/shell/scaled_world.hpp`, `oa/platform/display_modes/sdl.hpp`, `oa/platform/render_probe.hpp` |
| Battle's renderer, from above and turned | `oa/app/battle_card.hpp`, `oa/app/shell/battle_renderer.hpp` |
| Camera | `oa/app/shell/battle_camera.hpp`, `oa/app/shell/battle_camera_state.hpp` |
| OA layer | `oa/app/shell/game_surface.hpp`, `oa/app/shell/engine_services.hpp`, `oa/app/shell/window_services.hpp`, `oa/ui/oa_layer.hpp`, `oa/ui/kit/layout.hpp` |
| Library | `oa/ui/oa_layer/library_screen.hpp`, `oa/ui/library/library.hpp`, `oa/app/content/library.hpp`, `oa/app/shell/user_folder.hpp` |
| Settings | `oa/app/shell/settings_services.hpp`, `oa/ui/engine_settings.hpp`, `oa/platform/preferences.hpp` |
| Keys and scripted input | `oa/ui/key_bindings/input.hpp`, `oa/ui/key_bindings/layout.hpp`, `device_events.hpp` and `input_steps.hpp` of `src/app/automation` |
| Profile and frame | `oa/present/scene/render_profile.hpp`, `oa/present/scene/frame.hpp` |
| Drawing | `oa/present/drawing/copy.hpp`, `oa/present/drawing/cursor.hpp`, `oa/present/drawing/radar.hpp`, `oa/present/model_pipeline.hpp`, `oa/present/model_pipeline/mesh_raster.hpp`, `oa/present/output.hpp` |
| Model reader | `oa/formats/objects3d.hpp` |

`oa/test/three_do_bytes.hpp` is the tests' own writer of 3DO bytes.

## What the fixture leaves out

The fixture leaves these out rather than writing its own.

- **The Library's actions.** Its lists show what is installed. Getting, removing
  and choosing packages goes through `LibraryHost::perform`, which each game
  fills with its own.
- **The match's layer in the window's pixels.** The match is one frame of a
  fixed size, so the layer composes its screens into that frame
  (`OaLayer::compose_match`). On the front end the layer draws in the window.
