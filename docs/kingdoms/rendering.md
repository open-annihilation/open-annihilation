# Kingdoms rendering and card fidelity

Kingdoms offers three renderers: **Software**, **Hardware 2D** and **Full 3D**
([Kingdoms](README.md)). Software draws the 16-bit reference frame on the
processor and expands it to display RGB. Hardware 2D presents that same frame
through the graphics card. Full 3D draws the battlefield on the card, at the
battle's own size, with the card scene both games share
([src/present/card-scene](../../src/present/card-scene/README.md)), at any zoom.
A turned view of the same record is the live picture both games share
([src/kingdoms/present/live](../../src/kingdoms/present/live/README.md)).
Software and Hardware 2D scale Software's picture to zoom, and do not turn it.
Kingdoms offers the three renderers the game has; a preferences
file that still holds Legacy 3D's word reads as Full 3D.

The match records each frame's battlefield once
([src/kingdoms/present/scene](../../src/kingdoms/present/scene/README.md)).
Software replays that record, and the card scene draws the same one, with the
rules of the game's pictures. The panels, the pointer and the text are the
desktop layer Software draws, laid over the card's picture. When the card
cannot draw the scene, the battle goes on in Software and the player is told.

Every card renderer's top-down default view at zoom 1 is held to the Software
frame of the same battle state.

## Fidelity thresholds

For each representative battle scene at its native frame size and zoom 1:

- **Hardware 2D against Software:** every pixel must match Software before
  scaling (`differing_pixels == 0`).
- **Full 3D default view against Software:**
  - **Terrain and opaque sprites:** equal after expanding the 16-bit 1-5-5-5
    reference samples to 8-bit display channels.
  - **Blended sprites, shadows and fog:** within what the pixel's own blends
    can lose ([the blend rule](#the-blend-rule)).
  - **Lines:** covering the Software line within one pixel.
  - **Meshes:** at most 0.5% of battlefield pixels, all of them at a model,
    differ by more than both 2 levels per channel and the blend rule.
  - **Terrain tile seams:** no pixel but a model's is outside these rules where
    two 32-pixel tiles meet.
  - **Whole frame:** luminance SSIM at least `0.985` on the ITU-R BT.601
    luminance plane, guarding against systematic shifts that per-pixel bounds
    could miss.
- **Full 3D with Enhanced AA on:** compared after a box reduction of the
  anti-aliasing factor and held to luminance SSIM at least `0.97` only, since
  anti-aliasing is an intentional visual improvement rather than the classic
  pixel view.

## The blend rule

Software mixes channels of five bits and cuts what is left over at each mix;
the card mixes eight bits. The gap grows with the number of times a pixel was
mixed since something last covered it whole, so the bound is counted for each
pixel. It is the largest gap one channel can have over every pair of colours:

| Mixes by a strength of their own | Half-and-half mixes: 0 | 1 | 2 | 3 | 4 | 5 or more |
|---|---|---|---|---|---|---|
| none | 0 | 9 | 13 | 15 | 16 | 17 |
| one | 9 | 16 | 20 | 23 | 24 | 24 |
| two | 16 | 24 | 28 | 30 | not covered | not covered |

A tile of the shroud that fades from corner to corner counts as a mix by a
strength of its own. Software shades such a tile two pixels at a time and the
red of the first of each pair loses its lowest bit, so that channel may differ
by 17, 24, 28, 30 or 31, and by 24, 31, 35, 37 or 38 under one more mix by
strength. A pixel with more mixes than the rule covers fails.

Only the game knows what was mixed on a pixel, so the game compares: with
`--check-renderer-ladder` it replays the frame's record with a map of the
mixes and holds the card's picture to the rule
(`src/kingdoms/app/src/renderer_ladder.cpp`). `kingdoms-app-renderer-ladder`
holds the rule itself, and the card's fog against Software's tile by tile.
`kingdoms-app-card-models` holds installed models: moving pieces, shadows, a
unit under the sea, a dying one, a digger and shots.

## Smoothed structures

While the Visual page's anti-aliasing is on, as it is at first, Software alone
draws a finished structure smoothed: at twice the size, then halved. The card
draws its plain edges. A comparison therefore turns the option off
(`UNSMOOTHED` in `src/kingdoms/app/tests/battle_steps.py`), and no scene of
the fidelity check has a finished structure in view.

## The card fidelity check

The ctest `native-kingdoms-card-fidelity` (matched by
`ctest -R kingdoms-card-fidelity`, registered in
`src/kingdoms/app/CMakeLists.txt` when `OA_KINGDOMS_GAME_DIR` names an
installation) runs
`src/kingdoms/app/tests/check_native_card_fidelity.py` against
`open-annihilation` headlessly (`--game kingdoms --headless-check --skip-intro
--mute`, selecting `--renderer=software`, `--renderer=hardware-2d` and
`--renderer=full-3d`).

It renders representative battle scenes at `640x480` (covering Aramon, Veruna,
Taros, Zhon and, when Iron Plague is installed, Creon terrain; coastal water;
unit groups with models and shadows; a building under construction; a spell
shot in flight; the light round bursts; a tree on fire between its flames;
selection lines and health plates; fog edges; and the HUD) and one larger
battle at `1024x768`.

The check needs no graphics card. Full 3D's card picture is drawn by SDL's
software device, and the check fails if a renderer reports any other path, so a
renderer that fell back to the Software frame cannot pass by matching itself.
It does not measure how a particular card rounds or samples.

The card also reports what it drew. A scene names the least of each kind it
must show (sprites, models, shadows and shroud tiles), so a card that leaves
something out cannot pass by a small share of pixels.

For each scene in Full 3D the check first takes the game's own comparison: no
pixel outside the blend rule, none on a tile seam, and models within their
share. Then for each scene and non-Software renderer it reports and checks:

- `differing_pixels` (whole frame), split into `hud_differing_pixels` and
  `battlefield_differing_pixels`
- `within_two_levels_pixels` (battlefield pixels differing by 1 or 2 levels)
- `above_two_levels_pixels` and `above_two_levels_pct` (battlefield pixels
  differing by more than 2 levels)
- `above_two_levels_outside_one_px` (battlefield pixels differing by more than
  2 levels that have no matching Software pixel within 2 levels in the 3x3
  neighbourhood)
- `tile_seam_pixels` (battlefield pixels differing by more than 2 levels on a
  32-pixel terrain tile boundary)
- `max_channel_delta` (largest per-channel absolute difference)
- `luminance_ssim` (whole-frame 8x8-block luminance SSIM)

The recorded baseline lives beside the check at
`src/kingdoms/app/tests/card_fidelity/baseline.json`. The check fails whenever
any difference count rises above its baseline, luminance SSIM drops below its
baseline, or Hardware 2D differs from Software by any pixel before scaling.
`above_two_levels_pixels` counts blended pixels the blend rule allows, so it is
not zero. It is held to its baseline only.

Two checks run the game with a window on SDL's dummy driver.
`native-kingdoms-card-battle` starts a skirmish at 1280x1024 and checks that
the card backend drew it at that size, and `native-kingdoms-display` changes
sizes and renderers between and during battles.
Their script, `src/kingdoms/app/tests/check_native_display.py`, takes
`--video-driver` and `--render-driver` for a run by hand on a graphics card:
`--video-driver offscreen --render-driver opengl` draws the windows on a Linux
machine's card with no screen attached.

## Enhanced anti-aliasing

The Graphics page's **Enhanced anti-aliasing** row is the one both games
have. At 2x, 4x, 8x or 16x, Full 3D draws the battlefield into a target with
that many samples along each axis of a pixel and reduces it, each pixel the
mean of its samples, as far as the card's texture limit and the machine's
memory allow (`src/present/card-scene/src/world_target.cpp`, the target TA's
Full 3D uses). A model's edges are smoothed there, a see-through model's
among them; the ground and the game's pictures, whose texels are pixels at
zoom 1, stay as they are. The turned view asks the live picture for the same
samples. The panels and the text are laid over the reduced picture.

TA draws a zoomed-out battlefield through another target, which already holds
two texels a pixel, so its level adds nothing there. Kingdoms has no such
target and draws zoomed out through this one
(`full_supersampling::ZoomedOut`).

The level works in Full 3D alone. Kingdoms' Software and Hardware 2D draw
every unit at the game's own size, and the row's hint says so.

The ctest `native-kingdoms-aa`
(`src/kingdoms/app/tests/check_native_aa.py`) draws two scenes of the
fidelity check at 2x and 4x, from above and turned, and one of them zoomed
out by the wheel too, and holds:

- the report's `Card scene:` or `Turned view:` line to the level's
  `NxN samples a pixel`;
- the picture from above to luminance SSIM `0.97` against Software's, to no
  differing pixel outside the battlefield;
- the zoomed-out and the turned picture to luminance SSIM `0.97` against the
  same view at 8x;
- every picture to the seam rule of the tiled photos
  ([testing](../development/testing.md)): not more than 16 pixels over two
  levels beside a tile's edge that are more than half of all such pixels.
  From above that is against the card's plain picture, which the fidelity
  check holds to Software with no seam, and in the other views against 8x;
- each level's picture to differ from the plain one and from the level below.

Software draws neither a zoomed nor a turned view, and the plain picture of
either reads one texel of the ground a pixel where no texel lies on a pixel,
so more samples change the ground under every pixel. What the levels come
nearer to is the view with the most samples. The turned picture is also held
to `0.92` against its plain one, which catches a fault every level shares,
such as a picture of another place.

Where the ground's tiles meet in a turned view, the battle's report says:
`"tile_edges":true` in the input file asks for it.

Where no graphics card is present, as on the machines that run the check, the
processor draws the turned picture, with the same samples. For a run by hand
on a graphics card the script takes `--video-driver`, SDL's name for a
display that reaches the card, and then fails unless the card drew the view.

`native-kingdoms-card-battle` reads the row's hint and the graphics log over
a battle at 2x: the samples the card drew, at the map's scale and zoomed out,
and under Software that the level works in 3D.

## Updating and lowering the baseline

Baselines hold every rendering change to "no scene worse than before":

- **Lowering a baseline:** a change that reduces a scene's difference counts
  (or raises its luminance SSIM) may lower the stored baseline in the same
  commit by running:

  ```sh
  python3 src/kingdoms/app/tests/check_native_card_fidelity.py \
      /path/to/open-annihilation \
      /path/to/build/src/kingdoms/app/native-checks/skirmish --write-baseline
  ```

  The second path is the prefix of the order scripts the battle checks share,
  which configuring the build writes.

  Only lower a baseline when the change's report names the specific rendering
  improvement and the scenes whose counts dropped.
- **Never raise a baseline silently:** a difference count may not be raised
  above its stored baseline without a reviewed rendering decision documented in
  the change's report, and Hardware 2D must always remain at zero differing
  pixels before scaling.
