# Kingdoms rendering and card fidelity

Kingdoms offers three renderers: **Software**, **Hardware 2D** and **Full 3D**
([Kingdoms](README.md)). Software draws the 16-bit reference frame on the
processor and expands it to display RGB. Hardware 2D presents that same frame
through the graphics card. Full 3D draws the battlefield through the card in
the top-down default view and uses the live 3D camera when the view is turned
([src/kingdoms/present/live/README.md](../../src/kingdoms/present/live/README.md)).

Every card renderer's top-down default view at zoom 1 is held to the Software
frame of the same battle state.

## Fidelity thresholds

For each representative battle scene at its native frame size and zoom 1:

- **Hardware 2D against Software:** every pixel must match Software before
  scaling (`differing_pixels == 0`).
- **Full 3D default view against Software:**
  - **Terrain and opaque sprites:** equal after expanding the 16-bit 1-5-5-5
    reference samples to 8-bit display channels.
  - **Blended sprites, shadows and fog:** within 2 levels per channel.
  - **Lines:** covering the Software line within one pixel.
  - **Meshes:** at most 0.5% of battlefield pixels differ by more than 2 levels
    per channel, and none on a 32-pixel terrain tile seam.
  - **Whole frame:** luminance SSIM at least `0.985` on the ITU-R BT.601
    luminance plane, guarding against systematic shifts that per-pixel bounds
    could miss.
- **Full 3D with Enhanced AA on:** compared after a box reduction of the
  anti-aliasing factor and held to luminance SSIM at least `0.97` only, since
  anti-aliasing is an intentional visual improvement rather than the classic
  pixel view.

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
shot in flight; selection lines and health plates; fog edges; and the HUD) and
one larger battle at `1024x768`.

The check needs no graphics card. Full 3D's card picture is drawn by SDL's
software device, and the check fails if a renderer reports any other path, so a
renderer that fell back to the Software frame cannot pass by matching itself.
It does not measure how a particular card rounds or samples.

For each scene and non-Software renderer it reports and checks:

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
