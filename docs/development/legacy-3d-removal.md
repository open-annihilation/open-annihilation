# Removing Legacy 3D

This note is the design that the removal of Legacy 3D follows. It records
what Legacy 3D still draws, which machines fall to it, where Full 3D steps
down to once it is gone, how stored settings and flags move, and the order
in which the code goes. Line numbers are those of the tree the note was
written against (20 December 2026); a later reader looks up the named
routine, not the number.

The short answer: **Legacy 3D draws nothing that Full 3D does not draw, and
no machine measured falls to it except when the fall is forced.** Every
difference between the two turned views is a method that reaches the same
picture, or a rule about which unit keeps its whole model when a frame is
over its budget. The one service Legacy 3D gives the product, a turned view
whose models the processor places when the card places them wrongly, Full 3D
already has inside its own module.

## Contents

- [What Legacy 3D is](#what-legacy-3d-is)
- [What Legacy 3D draws that Full 3D does not](#what-legacy-3d-draws-that-full-3d-does-not)
- [Who steps down to Legacy 3D today](#who-steps-down-to-legacy-3d-today)
- [The step down after Legacy 3D](#the-step-down-after-legacy-3d)
- [Stored settings and flags](#stored-settings-and-flags)
- [The order of removal](#the-order-of-removal)

## What Legacy 3D is

The Graphics page offers four renderers
(`renderer_table`, `src/ui/engine-settings/include/oa/ui/engine_settings.hpp:843`).
Legacy 3D is the third. It is two things at once:

1. **A rung of the renderer chain.** Each built-in renderer builds on the one
   it falls back to (`kBuiltIn`, `src/app/runtime_renderers.cpp:104`). Legacy
   3D's rung is the Full tier's presentation, the battlefield drawn on the
   card (`RendererAccess::battlefield_attach`, which calls
   `set_full_presentation`). Full 3D's rung adds only "the turned view placed
   on the card" (`turned_attach`, `use_turned_module(true)`). So Full 3D today
   *contains* Legacy 3D's rung, and the default (top-down) view of both is the
   same Full tier: their frames at the default camera are identical.
2. **A second turned-view module.** `src/app/renderer_legacy_*` (28 files,
   55,278 lines, 33,263 of them outside tests) and
   `src/app/shaders/legacy-3d` (15 stages, 1,862 lines) are the turned view
   as release 0.9.3 drew it, kept beside Full 3D's `renderer_live_*` so that
   Full 3D could change without moving its pixels. The runtime drives either
   through one body: `FullTurned` and `LegacyTurned`
   (`src/app/runtime_live_renderer.cpp:291` and l.335) give the two modules'
   types and routines the same names, and `if constexpr (Parts::legacy)`
   branches (l.140, 150, 1796, 1802, 1873, 1990, 2187, 2325, 2765) hold
   where they differ. `Runtime::use_turned_module` (l.1298) chooses the
   module; `live_renderer_legacy_` holds the choice.

Legacy 3D reuses Full 3D's camera, frame crop, sight, lights layout and
overlay (`renderer_live_camera`, `renderer_live_frame`, `renderer_live_sight`,
`renderer_live_lights`, `renderer_live_overlay`); no Full 3D file includes a
Legacy 3D header. Of the fourteen shader stages the two share by name, twelve
differ only in the file their comments name; the model vertex stage and the
shadow cast vertex stage differ in how instances are listed, and
`live_shadow_procedural_vertex.glsl` is Legacy 3D's alone.

## What Legacy 3D draws that Full 3D does not

**In the default view: nothing.** Both draw it through the Full tier.

**In the turned view: nothing.** The table lists what the turned view
draws, where Legacy 3D draws it and where Full 3D does.

| What is drawn | Legacy 3D | Full 3D | Legacy 3D only |
|---|---|---|---|
| Ground, its tiles, structures' levelled plots, the ground drawn ahead of a moving camera | `renderer_legacy_scene.cpp` (`GroundBand`, `GroundCutBand`, `GroundAhead`) | `renderer_live_scene.cpp`, the same records | none |
| Water and its reflections | `renderer_legacy_gpu.cpp`, `WaterEffects` | `renderer_live_gpu.cpp`, the same | none |
| Unit and feature models, opaque and translucent | three index words a triangle, from the processor (`renderer_legacy_scene.cpp:7504-7588`) | instanced type groups (`group_card_listings`, `renderer_live_models.cpp:1089`) and runs | none |
| Body detail levels (low and medium bodies) | `body_lod_enabled`, `renderer_legacy_scene.hpp:813` | `plan_body_detail`, `renderer_live_scene.cpp:6677`; the same low and medium types (l.7737-7740) | none |
| Distance and budget markers | `UnitDetail::marker` | the same | none (see the budget rule below) |
| Unit shadows cast on the card | three index encodings: expanded, compact templates, procedural (`renderer_legacy_gpu.cpp:622-884`, l.1449-1607) | one instanced cast a type group (`group_card_casts`, `renderer_live_models.cpp:1131`); the same pieces and polygons cast | none |
| Sun shadows from a map's `suns` | `lay_sun_shadows` (shared) | the same | none |
| Lights, effects, depth cues, heat distortion, the overlay | shared code (`renderer_live_lights`, `renderer_live_overlay`) and the same shader stages | the same | none |
| Ground queries of the effect cards | a second ground index along the cards' axes (`GroundIndex`, `renderer_legacy_scene.cpp:8625`; `prepare_ground_queries` with the view direction, l.12204) | the world index, each triangle tested along the cards' axes (`renderer_live_scene.cpp:9374-9404`) | none: the greatest lift is kept either way |
| The pick under the pointer | every draw's index words (`renderer_legacy_picking.hpp`) | listed corners found again (`card_unit_corners`) | none: picking draws nothing |

Differences that change how the same picture is reached, which the
deletion takes with the module:

- **Face culling.** Legacy 3D drops a polygon whose averaged normal faces away
  on the processor (`renderer_legacy_scene.cpp:7562`) and draws with culling
  off (`renderer_legacy_gpu.cpp:1262`). Full 3D culls each triangle on the
  card (`SDL_GPU_CULLMODE_BACK`, `renderer_live_gpu.cpp:1083`). The view
  is orthographic, so they agree except on a twisted four-cornered polygon,
  where one fan triangle may differ.
- **Model vertex placement.** Legacy 3D places and projects every model
  vertex on the processor (`CardVertexCache`, `renderer_legacy_scene.cpp:7368`).
  Full 3D places them on the card with a compute pass
  (`card_transform_compute.glsl`) where the card can, and on the processor
  where it cannot (below).
- **Shadow depth.** Legacy 3D casts with a less-than depth test in cast order;
  Full 3D casts by type group with a not-equal test
  (`renderer_live_gpu.cpp:1230`), each cast at its own depth. A texel takes
  each cast's light once either way.
- **Parallel model cards** (`renderer_legacy_parallel_cards.hpp`) and the
  shadow index's own validation and counters
  (`renderer_legacy_shadow_index_validation.hpp`,
  `renderer_legacy_shadow_index_counts.hpp`) serve only those encodings.

One rule differs in what a crowded frame shows:

- **Which units keep their whole model when the frame is over its budget.**
  Legacy 3D ranks units by their size on screen
  (`renderer_legacy_scene.cpp:6509-6515`) and charges a shadow cast on the
  card against the shadows' allowance (l.6273-6274). Full 3D ranks the
  nearer first, then the larger (`keeps_model_before`,
  `renderer_live_scene.cpp:6772`), and a card-cast shadow takes nothing of
  the allowance (l.6574-6579). In a frame over its budget Legacy 3D can show
  a marker where Full 3D shows the model; Full 3D never shows less. A
  20,000-unit fly-over stops at its geometry budget on its first frame in
  Legacy 3D and draws all 300 frames in Full 3D.

Measured: director renders of the same turned shot differ between the two
renderers in 2 and 7 pixels (of a 1440-wide still, at frames 150 and 300),
the same pixels on an Apple M2 Ultra (Metal) and on an NVIDIA Tesla T4
(Vulkan); that is the renderers' own difference, not a driver's.

What Full 3D draws that Legacy 3D does not: graphics packs' unit shaders
(`PackShadedRange`, `renderer_live_gpu.cpp:3341`), installed truecolour
face pictures (`Scene::installed_faces`), replacement textures, materials and
surface maps (Legacy 3D reads only a pack's map `suns`), the build preview
in its palette colours (Legacy 3D's outline is a fixed green), and model
vertices placed on the card.

Code outside the module that Full 3D uses and Legacy 3D names: one line.
`src/app/ground_picture.cpp:468-469` takes the atlas limit as the smaller of
`renderer_legacy_gpu::largest_edge` and `renderer_live_gpu::largest_edge`;
it becomes Full 3D's alone. Nothing else needs to move before deletion.

## Who steps down to Legacy 3D today

### How the step down happens

`Runtime::run_full_3d_check_if_due` (`src/app/runtime_renderers.cpp:254`)
runs once per 3D device, adapter and engine build, at the first frame of a
match that may turn its view, in the game's own window on a real video
driver. A headless check, a director and a video driver that draws no window
never run it unless `--fail-full-3d-check` asks. It then:

- **makes the turned view's device** (`open_turned_view_device`). If none
  can be made, it calls `step_down_from_full_3d` with "no graphics device
  could be made" (l.272-280);
- **places a test scene** of 1,152 vertices on the card
  (`run_full_3d_check`, `src/app/full_3d_check.hpp`) and holds each, bit for
  bit, to where the processor places it. A difference calls
  `step_down_from_full_3d` with the vertex that differed (l.300).

`Runtime::step_down_from_full_3d` (l.303) logs "Full 3D stops (...); the game
uses Legacy 3D", records `full-3d-unusable.gpu-<interface>` against the 3D
device, and makes Legacy 3D the active renderer. The next start honours the
record ("renderer asked: Full 3D; starts as Legacy 3D (Full 3D failed on this
graphics card before)") and tells it once on the main menu.

A third reason, `TurnedCardReason::placement_refused`
(`src/app/shell/include/oa/app/shell/renderer_registry.hpp:163`), is
never set by the product: only the registry's own test sets it.

A device that cannot be made gives Legacy 3D no turned view either: both
modules make their device with the same `render_probe::create_gpu_device`
call (`renderer_legacy_gpu.cpp:2563`, `renderer_live_gpu.cpp:2286`), and
where none is made the turned view's keys stay the game's
(`Runtime::answer_live_view_key`, `runtime_live_renderer.cpp:1353`). So the
only machine Legacy 3D serves is one whose card makes a device but places
vertices otherwise than the processor. One such driver was seen: Mesa's
KosmicKrisp (Vulkan over Metal) placed 83,666 of 96,000 test vertices
wrongly through a compiler fault in its multiply; Legacy 3D drew correctly
there, since the processor placed its vertices. The card transform now
multiplies with the interface's own product, and that driver places every
vertex.

### Per machine

| Machine | Graphics | What happens with Full 3D asked | Log |
|---|---|---|---|
| Mac Studio, Apple M2 Ultra | Metal | **self-check passes**; Full 3D | `graphics: Full 3D self-check: 1152 vertices placed in 6 ms, as the processor places them` (24 starts at 5 to 9 ms, suite case `macos-turned-view-speed`, 12 December 2026, after `graphics: metal on cocoa (Apple M2 Ultra), textures up to 16384; full tier: the graphics card draws the battlefield and scales the interface`) |
| Windows x64, NVIDIA Tesla T4, Windows Server 2022, driver 621.14 | Vulkan device; the window on the system's own interface (OpenGL in a service session) | **self-check passes**; Full 3D | `graphics: Full 3D self-check: 1152 vertices placed in 14 ms, as the processor places them` (30 November 2026; 925 ms the first time, on an empty shader cache) |
| Windows x64, NVIDIA L4 | Vulkan device | **self-check passes**; Full 3D | `graphics: Full 3D self-check: 1152 vertices placed in 12 ms, as the processor places them` (1 December 2026; 137 ms on an empty shader cache) |
| The build farm's Linux lanes (x86-64, no graphics card, SDL's dummy video driver) | none | never reaches the card: **Software** (or Hardware 2D where a check forces the tier); the self-check never runs | `SKIP: card transform: no graphics device: No supported SDL_GPU backend found!` (`app-card-transform-gpu`, 20 December 2026); `graphics: renderer Hardware 2D in place of Full 3D: the graphics card cannot draw the battlefield` and `graphics: renderer asked: Hardware 2D; starts as Software (the graphics card cannot present the frames)` (`native-renderer-ladder`, the same day) |
| The build farm's Windows lane | none | builds only; the game is not run there | none |
| lavapipe (Mesa's Vulkan on the processor), on the Mac Studio and on Windows on Arm in a Parallels VM | Vulkan device, type cpu | the card transform agrees with the processor: `app-card-transform-gpu` passes and `app-card-transform-gpu-data` finds 0 of 608 models differing (the self-check's comparison, at larger scale); a Windows on Arm package drew Full 3D on lavapipe | `app-card-transform-gpu` pass and "drew 100 frames as Full 3D" from `--check-director-render` (30 November 2026); the self-check's own log line has not been recorded on lavapipe |
| Windows 11 on Arm VM | none: the Microsoft Basic Render Driver | **Software**: the adapter rasterises on the processor (`assess_renderer` gives `software_rasteriser`, `src/app/shell/src/render_policy.cpp:43`), so the card tier is not offered and the self-check never runs | the suite's cases ask for Software: `graphics: direct3d11 on windows (Microsoft Basic Render Driver), textures up to 16384; standard tier: the processor draws everything (hardware acceleration is off)`. A start that asks for Full 3D has not been recorded on this VM |
| Windows XP VM, modern (1.5 GB) and period (0.75 GB) | none | **Software** | `graphics: renderer gpu refused: No supported SDL_GPU backend found!`, `graphics: software on windows, textures of any size; standard tier: the processor draws everything (it needs at least 2 GB of memory)`, `graphics: renderer asked: Full 3D; starts as Software (the graphics card cannot present the frames)` (suite case `xp-period-memory-floor`, 13 December 2026) |
| Windows 95 VM (64 MiB, Cirrus GD5446) | none | **Software** | `graphics: renderer gpu refused: No supported SDL_GPU backend found!`, `graphics: software on windows, textures of any size; standard tier: the processor draws everything (it needs at least 2 GB of memory)` (the suite's Windows 95 engine journey, which asks for Software, 13 December 2026); a start asking for Full 3D falls the same way, by the tier |

Every "Full 3D stops (...); the game uses Legacy 3D" line recorded on these
machines came from `--fail-full-3d-check` (its failure always names vertex
1151 of 1152). No machine has been seen to fall to Legacy 3D by itself.
Machines without a usable card fall to Software through the tier, never
through Legacy 3D.

Total Annihilation: Kingdoms never offers Legacy 3D on its Graphics page
(`src/ui/settings/src/settings_dialog.cpp:262`) and runs no self-check. Its
`--renderer=legacy-3d` reaches the turned ground snapshot of
`--check-live-renderer` through `renderer_legacy_gpu::render`
(`src/app/ground_picture.cpp:722-730`, the ground renderer case
`legacy-3d-turned`) and its renderer ladder cases
(`src/kingdoms/app/CMakeLists.txt:1093` and the other "Renderer ladder:
legacy-3d" lines), and four native checks name it
(`check_native_battle.py:257`, `check_native_campaign.py:219`,
`check_native_skirmish.py:544`, `check_native_switch.py:266`).

## The step down after Legacy 3D

**Recommendation: Full 3D never leaves Full 3D for a turned-view fault. It
takes one of two smaller steps, then the tier's own chain as today:**

| Rung | When | What draws | Log and notice |
|---|---|---|---|
| Full 3D | the self-check passes, or is cached as passed | the Full tier; the turned view with models placed on the card | as today |
| Full 3D, models placed by the processor | the self-check fails: the card makes a device but places vertices otherwise | the Full tier; the turned view, its models placed by the processor | `Full 3D self-check: ...` with the failure, then one line saying that the processor places the turned view's models; the main menu tells it once |
| Full 3D, turning refused | no device can be made for the turned view | the Full tier's default view; turning is refused | "Turning the view needs graphics support this machine does not have." where a turn is asked |
| Hardware 2D, then Software | the card cannot draw the battlefield, or cannot present the frames | as today | as today |

The first new rung is what Legacy 3D gives a failing card today, without
Legacy 3D's code. Full 3D already draws its turned view with the processor's
placement whenever its context forbids the card's:
`renderer_live_gpu::Context::placement_allowed`
(`src/app/renderer_live_gpu.hpp:153`) set false makes `draws_placements`
false (`renderer_live_gpu.cpp:2482`), the runtime then asks for no
placements (`inputs.models_placed_on_card`, `runtime_live_renderer.cpp:1811`),
and each model gives its own processor-placed vertices, as on a card without
the transforms. The self-check tests only the card's placement, so a card
that fails it still draws the rest of Full 3D. The path has its tests
(`renderer_live_gpu_test.cpp:4474`, `renderer_live_scene_test.cpp:7939`). On
the KosmicKrisp fault above it is the path that would have drawn correctly.
Its cost is the processor's placement, which Legacy 3D pays today: in a
crowded frame the budget shows markers sooner than with the card's placement.

The second new rung was proposed first for every fault, and it is what such a
machine already gets: where no device is made, neither module turns the
view. It adds only the notice. If the first rung is not accepted, a failed
self-check takes this rung too, and the chain is Full 3D (turning refused),
then Hardware 2D, then Software.

The record stays `full-3d-unusable.gpu-<interface>` with its failure kind
(`RecordedFailure::check` for a failed self-check, `card` for a device that
could not be made, `src/app/shell/include/oa/app/shell/renderer_records.hpp:194`),
read as the rung it names: `check` the processor's placement, `card` turning
refused. The main menu's notice ("Full 3D could not start on this graphics
card, so the game now uses Legacy 3D...", `src/app/runtime_notices.cpp:62`
and `src/app/include/oa/app/interface_words.hpp:194`) says instead what the
player loses, and `TurnedCardReason::placement_refused`, which nothing sets,
goes.

## Stored settings and flags

- **`open-annihilation.renderer` = `legacy-3d`** reads as `full-3d`.
  `stored_renderer` (`src/ui/engine-settings/src/engine_settings.cpp:265`)
  finds the word through `renderer_from_text`; with the row gone, the word
  needs its own case there, logged once ("the renderer legacy-3d is now
  full-3d"). It is rewritten at the next save. `store` writes the key only
  when the renderer changed or erases it at the default (l.1330-1342), and
  Full 3D is the default, so the migration must mark the key as changed or
  erase it; otherwise the old word stays in the file. The Kingdoms settings
  dialog reads the same word (`src/ui/settings/src/settings_dialog.cpp:76`)
  and takes the same case.
- **`open-annihilation.hardware-acceleration`** without a renderer key
  already reads `full` as Full 3D (`renderer_for`); nothing changes.
- **`--renderer=legacy-3d`** (`src/app/startup.cpp:2313`) and **`--legacy-3d`**
  (`Options::legacy_3d`, `startup.cpp:1300`, read in `Runtime::asked_renderer`
  and `off_screen_turned_on_card`) run as Full 3D for one release with a
  warning naming the change, then are refused. During that release
  `--legacy-3d` is a no-op over `--renderer=full-3d`, not a way to force the
  processor's placement.
- **Records.** A `full-3d-unusable.gpu-<interface>` record written before the
  change is read as the rung its failure kind names (above). No record needs
  rewriting.
- **The renderer's number.** `Renderer` (`engine_settings.hpp:808`) is
  numbered in the order of `renderer_table`, `kBuiltIn` is indexed by it
  (`renderer_hooks`, `runtime_renderers.cpp:144`) and the Graphics page's
  stepper follows `renderers` (l.892). Taking out `legacy_3d` renumbers
  `full_3d`; nothing stores the number, but every table indexed by it changes
  in the same commit.

## The order of removal

The removal is two changes, in this order. Each leaves every check passing.

**First: Legacy 3D stops being a renderer.** The settings, flags and the step
down change; the module stays, unused by the product.

1. Move the Full tier's presentation (`battlefield_up`, `battlefield_attach`,
   `battlefield_detach`) from Legacy 3D's rung into Full 3D's: Full 3D then
   builds on Hardware 2D, and `renderer_table` has three rows, Full 3D's
   fallback Hardware 2D (`engine_settings.hpp:875`).
2. Replace `step_down_from_full_3d`'s switch to Legacy 3D with the two rungs
   above: on a failed check, `placement_allowed = false` on Full 3D's context;
   on no device, turning refused with the notice. The renderer ladder check's
   `records-full-3d` case (`runtime_renderer_ladder_check.cpp:2632`), with
   `--fail-full-3d-check`, then expects Full 3D with the processor's
   placement, and under SDL's dummy video driver (no device) Full 3D with
   turning refused.
3. The migration of the stored word and the two flags (above), with tests in
   `engine_settings_test.cpp` and `startup_test.cpp`.
4. The Graphics page in both games offers three renderers. Its words that name Legacy 3D (the renderer's caption and the three
   "Legacy 3D in use" and "takes effect" lines,
   `src/ui/engine-settings/include/oa/ui/engine_settings/interface_words.hpp:215-217`)
   go, with their translations in `languages/interface.tdf` (l.5112, l.7672-7696),
   the comments of `engine_settings/dialog.hpp` and the cases of `dialog_test.cpp`,
   `acceleration_status_test.cpp` and `renderer_registry_test.cpp` that name
   Legacy 3D; `Options::legacy_3d`'s comment in `src/app/include/oa/app/app.hpp`
   (l.1231-1235, l.1254) follows the flag. Every row locked
   "Needs Legacy 3D or Full 3D" reads "Needs Full 3D"
   (`settings_rows.cpp:1635`, l.4049; `acceleration_status.cpp:176`;
   `renderer_picture.cpp:49`, l.66, l.92).
5. Kingdoms' `legacy-3d` renderer ladder and ground renderer cases and the
   four native checks name three renderers.
6. Documents: `docs/settings.md`, `docs/command-line.md`, `docs/director.md`,
   `docs/mods/graphics-pack-guide.md`, `docs/mods/graphics-pack-standard.md`,
   [pluggable-renderers.md](pluggable-renderers.md), and the READMEs of
   `src/app`, `src/formats/graphics-pack`, `src/present/gpu-world`,
   `src/present/materials`, `src/present/renderer`, `src/ui/engine-settings`,
   `src/platform/preferences`, `src/kingdoms/app` and
   `src/kingdoms/present/live`.

7. The regression suite, in its own repository, follows the same change:
   its Legacy 3D card-picture case (`cases/renderers/macos-legacy-card-picture.yaml`,
   which passes `--renderer=legacy-3d`) is retired, the live picture case
   (`macos-live-picture.yaml`) keeps its stored frame and its check that
   "the game uses Legacy 3D" is absent becomes a check on the new step-down
   line, and `cases/renderers/README.md` describes three renderers.

No default-view pixel moves: the default view was the Full tier before and
after.

**Second: the module is deleted.**

1. `ground_picture.cpp:468-469` takes Full 3D's `largest_edge` alone, and
   its Legacy 3D route (l.722-730) goes, unless the Kingdoms card work has
   removed the file first.
2. `runtime_live_renderer.cpp`: `LegacyTurned`, the `legacy` member of
   `LiveRenderer`, `turned(visit)`'s second arm, every
   `if constexpr (Parts::legacy)` branch (keeping the Full 3D side),
   `set_live_renderer_legacy`, `use_turned_module` and `live_renderer_legacy_`
   (`runtime.hpp`), and `turned_module_frames_`' second counter. The
   generic lambdas may stay generic or take Full 3D's parts directly.
3. The Legacy 3D overload of `resolve_root_prefix_fallbacks`
   (`match_models.hpp:46` and l.303-307, `runtime_match_render.cpp:28` and
   l.1775-1781), `bind_live_picture_replacements`' `legacy` parameter
   (`live_picture_replacements.hpp:23`) and `unbind_live_unit_shading`'s
   Legacy 3D call.
4. `runtime_director.cpp` (l.1850-1853), `runtime_render_tier.cpp` (l.40),
   `runtime.cpp` (l.387-388), `runtime_pack_limits_check.cpp`,
   `runtime_map_side_check.cpp` and `runtime_renderer_ladder_check.cpp` lose
   their Legacy 3D cases; `director_output_test.cpp` its "Legacy 3D"
   picture.
5. Every `src/app/renderer_legacy_*` file, `src/app/shaders/legacy-3d`, the
   Legacy 3D part of `tools/make_live_shaders.py` (l.45-54, l.91-121), the
   library `oa-app-renderer-legacy`, its tests `app-renderer-legacy-scene`
   and `app-renderer-legacy-gpu`, and `native-live-renderer-legacy` and
   `native-director-render-legacy` (root `CMakeLists.txt`, l.775-802, the
   `oa-game` link at l.1871, l.2143-2149, l.4599-4606).
6. Comments that name Legacy 3D: `full_3d_check.hpp`, `renderer_hooks.hpp`,
   `runtime_engine_settings.cpp`, `runtime_present.cpp`,
   `live_unit_shading.hpp`, `live_picture_replacements_test.cpp`,
   `renderer_live_gpu_test.cpp`, `sun_shadow_frame_test.cpp`,
   `src/app/CMakeLists.txt`, `frame_pacing.hpp`, `renderer_picture.hpp`,
   `renderer_records.hpp`, `renderer_registry.hpp`, `graphics_report.cpp`,
   `src/present/renderer/include/oa/present/renderer.hpp`,
   `src/present/gpu-world/include/oa/present/gpu_world/sun_shadows.hpp`
   (l.227, l.347) and
   `src/present/shader-packs/include/oa/present/shader_packs/unit_shading.hpp`.

After both, `git grep -n "legacy_3d\|renderer_legacy\|live_renderer_legacy_"`
over `src`, `tools` and `docs` finds only the migration and its tests.
