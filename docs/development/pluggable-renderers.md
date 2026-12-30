# Pluggable renderers and a classic-first 3D view

Status: the player chooses one of three built-in renderers (Software,
Hardware 2D, Full 3D) under Graphics, from a registry of
renderers with hooks; the game falls back along their order, telling the
player once, where one cannot start. See
[The built-in renderers](#the-built-in-renderers) and
[How to add a renderer](#how-to-add-a-renderer). Legacy 3D, a fourth
renderer of earlier versions, is no longer one
([legacy-3d-removal.md](legacy-3d-removal.md)). The battlefield
pictures are drawn through the renderer seam
([src/present/renderer](../../src/present/renderer/README.md)): what the
renderer can do, the resources it keeps, the draw and the teardown. What
they draw is unchanged. A renderer that lacks a capability refuses the
setting that needs it, and the classic view is used. Programmable materials
are their own claim, and none of the four pictures claims them. The live
camera is enabled by default through Graphics settings. This branch also
includes an offscreen renderer comparison. The classic orientation uses the
existing renderer. Optional lighting and heat effects work in the classic
and live 3D views.

## Intended experience

Every match opens in the familiar classic projection. Turning off the optional
effects preserves the existing engine picture. Full acceleration permits mouse panning and constrained
rotation. An explicit **Unlock camera** setting permits angles that expose
the limitations of painted terrain and sprite artwork. **Reset view** always
returns to the exact classic projection. All additional effects are optional
and enabled by default, with separate Graphics switches in either view.

## Fit with the engine

The [Full tier](../../src/totala/app/runtime_full.cpp) already uses
[GPU asset preparation](../../src/present/gpu-world/README.md) for terrain,
sprites and model meshes. Its [card commands](../../src/present/card/README.md)
carry projected 2D vertices. That path stays, and so does the picture the
processor draws.

The renderer seam
([src/present/renderer](../../src/present/renderer/README.md),
`oa::present::renderer`) is the path from a prepared frame to the renderer
that draws it. A renderer registers hooks: a context pointer, and operations
for capabilities, creating resources, resizing, drawing and teardown. A null
operation is skipped. The draw is that picture's own draw, and the context
is that picture's own state. The seam asks whether the registered renderer
has the capability a setting needs. Where it does not, the setting is
refused and the classic view is what draws. Failing to create resources
refuses the same way. What a built-in renderer can do is its row of
`renderer_table`, and that row's type is the seam's `Capabilities`. Depth,
programmable materials, heat distortion and replacement models are claims of
their own, written in that one place. A renderer that claims replacement
models draws a unit from the model an installed graphics pack gives, with
the pack's pictures and the owner's colour: Software and Hardware 2D claim
it and read nothing else of a pack, the processor drawing the model through
the raster both games share (`model_pipeline::draw_mesh`); Full 3D claims it
beside programmable materials, which bring a pack's other parts. Full 3D
alone claims depth and heat distortion.
Both games' Software and Hardware 2D draw a pack's models this way. In
Kingdoms the walk of the world records a replaced unit as a mesh with no
rectangle of the game's own picture, and its display draws that mesh at its
place among the others (`present::scene::PackDraws`), from planes kept until
the unit moves or shows otherwise. Kingdoms' Full 3D draws a pack's
pictures of units, terrain and sprites, and its unit shaders, from both
views. The card executor has no shader stage, so while a ready shader draws a
unit of the view from above, the live picture draws that view through an
unturned camera (`LivePictureHooks::shades`, `MatchCamera::above`), and the
card lays it down as it does a turned one. Total Annihilation draws no replacement
sprite yet.

The app owns renderer selection, input and fallback
([renderer_registry.hpp](../../src/app/shell/include/oa/app/shell/renderer_registry.hpp),
[renderer_hooks.hpp](../../src/totala/app/renderer_hooks.hpp)). Those hooks say
which renderer is up. The seam says how a frame is drawn once it is.
Renderer implementations read canonical state and shared decoded assets;
they own graphics resources and presentation-only caches. They must not
change simulation, saved-game layouts, gameplay visibility or random
streams. The picture's draw reads the prepared frame. The seam does not
read that frame, and it does not write the simulation.

The battlefield pictures are registered on the seam by the app. The
session holds one classic slot and one live slot. Software and Hardware 2D
enter the classic slot (the world bands). Full 3D enters the live slot
(its turned view). While it is chosen, the card executor is the classic
slot beside it. The seam does not
draw the megamap, the fog passes, the HUD, the far view, `compose_overlay`,
or the rest of the presentation outside those pictures.

Dynamic library loading and a stable external binary interface stay
deferred. Future extension registration should use the existing
[extension boundary](../../src/totala/app/include/oa/app/extension.hpp), with the
required contract version change. Graphics access must follow the engine's
[runtime loading rule](conventions.md#link-no-graphics-api).

A fallback resets camera orientation while retaining its map focus; the
match continues unchanged. The native live-renderer check is that case:
turning a classic view under Full pulls the place in, and turning back
leaves the classic place and its remembered centre, with the frame still
drawn (`BattleCamera::settle_turn`).

## The built-in renderers

The renderer table
([engine_settings.hpp](../../src/ui/engine-settings/include/oa/ui/engine_settings.hpp),
`renderer_table`) describes each renderer once: its word in the preferences
and on `--renderer`, its caption, the level of hardware acceleration it
presents with, what it can do (`RendererCapabilities`, the seam's
`Capabilities`: uses the card, draws the battlefield on the card, has the
turned view, places that view on the card, draws the effects, and on their
own depth, programmable materials, heat distortion and replacement models)
and the renderer it falls back to.

| Renderer | Presents with | Adds over its fallback | Falls back to |
| --- | --- | --- | --- |
| Software | Off | the processor draws and scales every frame | none |
| Hardware 2D | Basic | the accelerated presentation and its memory guard | Software |
| Full 3D | Full | the battlefield drawn on the card; the turned view, placed on the card | Hardware 2D |

Selection is pure
([renderer_registry.hpp](../../src/app/shell/include/oa/app/shell/renderer_registry.hpp)):
the run asks for a renderer (`Runtime::asked_renderer`: a renderer flag,
else the setting); the tier decision (`render_policy::decide_render_tier`,
for the level the asked renderer presents with) says whether the card can
present the frames and draw the battlefield; Full 3D's own facts
(`TurnedCardFacts`: a full-3d-unusable record, the turned view's device,
its self-check) say whether the turned view can be placed on the card, and
never take Full 3D off the card (`turned_view`: on the card, its models
placed by the processor, or refused). `select_renderer` takes the asked
renderer, or the first along its fallback chain whose needs that offer
meets.

The runtime's side ([renderer_hooks.hpp](../../src/totala/app/renderer_hooks.hpp),
[runtime_renderers.cpp](../../src/totala/app/runtime_renderers.cpp)) gives each
renderer hooks: an availability probe, `up`, `attach`, a part of each frame,
and `detach`. Each renderer builds on the one it falls back to: switching
detaches from the top what the new renderer does not build on, then attaches
from the bottom what it does. `Runtime::update_render_tier` decides the
renderer before each frame and switches to it; `Runtime::run_renderer_frames`
runs each layer's frame hook before the frame is composed (Hardware 2D's
memory guard, Full 3D's self-check); `Runtime::active_renderer` says which
draws. The presentation predicates (`accelerated_presentation`,
`full_presentation`, `live_renderer_active`) stay as the runtime state of
those capabilities; `live_renderer_active` asks the active renderer for a
turned view.

Every step down is a renderer record told once on the main menu
([renderer_records.hpp](../../src/app/shell/include/oa/app/shell/renderer_records.hpp)):
accelerated-unusable (now Software), full-unusable (now Hardware 2D) and
full-3d-unusable (still Full 3D, with less of its turned view). Full 3D
checks itself once per 3D device,
adapter and engine build
([full_3d_check.hpp](../../src/totala/app/full_3d_check.hpp)): at the first frame
of a match in its own window it places a small scene of piece chains with
the turned view's compute pass, and holds every vertex, bit for bit, to
where the processor places it. A pass is cached as `full-3d-checked`. A
failure records full-3d-unusable as `check`, and Full 3D draws on with the
processor placing the turned view's models
(`renderer_live_gpu::Context::placement_allowed`); the default view does
not change. A device that cannot be made records it as `card`, and Full 3D
draws on with the turn refused: the camera is told that no turned view is
drawable, and a drag or key that asks for one is answered in the match's
messages (`Runtime::tell_turn_refused`). Either record is honoured by the
next start, which says so once on the main menu.
`--fail-full-3d-check` forces the failure, for checks and for showing the
step down; under SDL's dummy video driver no device is made, so there it
shows the refused turn.

Full 3D's two keys belong to the graphics device its turned view draws on,
not to the window's renderer, which may be another interface on another
card (an OpenGL window over a Vulkan device, or a laptop whose window and
3D device sit on different cards). They are named by the device's interface
on SDL's GPU interface, `full-3d-unusable.gpu-vulkan` or
`full-3d-checked.gpu-metal`, and their values carry the device's own adapter
and the engine build (`check Example Graphics 3000 0.9.4+…`). A start reads them
before any device exists: `RendererHost::full_3d_device` asks SDL which
interface it would make the device on, as `SDL_CreateGPUDevice` picks it
(`SDL_GPU_DRIVER`, else the first interface that takes the SPIR-V and Metal
shaders with the card preference), without making one, and only where the
records hold such a record at all; where SDL would pick none the name is
`gpu-none`. A record of that name keeps Full 3D off whatever adapter it
names, since the adapter cannot be read until the device is made. When the
self-check makes the device, its interface and adapter are noted
(`note_full_3d_device`): a record or cache of the same interface made on
another adapter is dropped, so a new card tries again, and so does every
new engine build, `--renderer=full-3d`, and the dialog's fresh try. A change
of the window's driver or adapter leaves them. Keys under a window driver's
name (`full-3d-unusable.opengl`), which earlier development builds of 0.9.4
wrote, are dropped as the file is read.

The graphics card setting (Automatic, Power saving, High performance) is
read before the window opens and applies from the next start: SDL_GPU devices
are made with the low-power preference, the window's renderer is asked
through SDL's hints, and on Windows the per-program preference the system's
Graphics settings keep is written or removed (see
[graphics-preference](../../src/platform/graphics-preference/README.md)).

## How to add a renderer

1. **Describe it.** Add its enumerator to `Renderer` and its entry to
   `renderer_table` in `engine_settings.hpp`, in the order the Graphics page
   offers it: its word (what `--renderer` and the preferences keep), caption,
   the level of hardware acceleration it presents with, what it can do, and
   the renderer it falls back to. The table's static assertion keeps every
   fallback lower in the table, so a fall always ends at Software. Add its
   caption to the interface words with its translations.
2. **Say what it needs.** If it needs something of the machine no renderer
   needed before, add the capability to `RendererCapabilities`, the offer of
   it to `renderer_registry::Offer` (`offer_for`) and the check to
   `renderer_registry::shortfall`, with what keeps it from being offered (as
   `TurnedCardFacts` does for Full 3D). Otherwise its capabilities decide
   alone.
3. **Give it hooks.** Add its entry to `kBuiltIn` in `runtime_renderers.cpp`,
   in table order: `available` (normally `can_draw<Renderer::...>`), `up`,
   `attach` and `detach` for what it adds over its fallback, which is up
   whenever it attaches, and `frame` for its part of each frame, or null. Its
   implementation owns its graphics resources; it reads canonical state and
   never changes the simulation, saved games or random streams. A renderer
   of its own module is selected from its `attach` and `detach`.
   The picture itself is drawn through the seam. Register it with
   `bind_picture` on the classic path or the live path, with its own draw
   and its own state as the context, and hand the frame over with `present`.
   The prepared frame stays in the app; the seam does not read it. A setting
   the registration's capabilities do not include is refused, and the classic
   view draws. Where the game decides the turned view or the effects, it asks
   the registered picture, or checks the same row through the seam. Heat
   distortion is that row's claim and stays the player's setting.
4. **Fall back and tell.** If it can fail where its fallback cannot, give it
   a record in `renderer_records.hpp` (a key, `RecordKind`, `NoticeKind`, the
   notice's text in `runtime_notices.cpp`) naming the renderer the game now
   uses, and make the failure step down at once (as
   `Runtime::step_down_from_full_3d` does).
5. **Test it.** Selection and fallback order in `renderer_registry_test.cpp`;
   its record in `renderer_records_test.cpp` and the renderer ladder check;
   its status in `acceleration_status_test.cpp`; its pictures in the native
   checks with `--renderer=<word>`.

## The main visual risk

The [classic camera](../../src/totala/present/world-renderer/src/camera.cpp)
projects approximately as `screen_x = x`, `screen_y = z - height / 2`,
before camera offset, zoom and integer rounding. A conventional overhead
camera will not reproduce that picture.

Give the 3D renderer an explicit classic projection. Investigate terrain
texture coordinates derived from the reference projection, so heightfield
geometry does not shift the painted map in the initial view. Keep the baked
terrain shading as the base colour; do not add a second directional-light
pass by default. Additional lighting is a separate contribution.

This needs a proof: cliffs, occluded ground and sprite features may not have
enough artwork to look correct from arbitrary directions. Constrained motion
limits that exposure; unlocking accepts it. Existing Full shading and
sampling approximations also mean that Full output alone is not a sufficient
reference for base-game visual parity.

## Camera proposal

Keep existing selection and command bindings. Trial middle-drag for pan,
a modifier plus middle-drag for orbit, and wheel zoom anchored to the ground
beneath the pointer, after checking current binding conflicts.

Trial yaw limits of plus or minus 45 degrees from the classic orientation,
no roll, and elevation changes of plus or minus 20 degrees around the
reference view. Continue evaluating these limits on real map art.
Unlocking permits full yaw and a wider elevation range, while retaining
terrain clearance and valid near/far planes. Re-locking eases into the valid
range. Camera state belongs in presentation preferences, outside packed game
records; a new match still starts in the classic orientation.

Picking, drag selection, build placement, command markers and the minimap
view footprint must use the active projection. Share project/unproject
operations with the input layer. Screen-space UI remains unaffected.

## Three small proofs of concept

| Proof | Small demonstration | Evidence to keep | Decision it enables |
|---|---|---|---|
| Classic view and renderer seam | Select either renderer at launch for one frozen scene: terrain with a cliff, a unit, a tree and a wreck. The experimental path uses depth and world geometry but starts at the classic projection. | Matching captures and a difference image at native zoom; label comparison against the existing engine separately from comparison against the base game. Record positional, colour and occlusion differences. | Whether the seam and terrain projection are viable before expanding scope. |
| Constrained camera | Pan and orbit that same scene within limits, unlock, then reset. Add a ground cursor, one build footprint and a minimap footprint. | Short capture showing the worst permitted angles, cursor alignment and exact return to the starting view. Repeat on a second map with strong baked shading. | How much motion the original artwork tolerates, and whether picking stays usable. |
| Optional effects | One tank firing near another, one destroyed unit and one builder constructing a unit. Toggle each effect independently. | Side-by-side effects-off/on captures, a cooling sequence, frame time and light counts; include a hidden source behind fog. | Whether the effects improve readability within a bounded cost and without information leaks. |

The first experiment has an offscreen implementation described below; the
camera and effects experiments remain proposals. Reuse locally
installed game assets and keep captures out of Git. Use the real application
through `run.sh` for interactive review; automated captures remain headless.
Do the first proof before committing to a graphics backend or broad refactor.

## Optional lighting and heat effects

Graphics offers four independent switches, enabled by default: **Coloured
weapon lighting**, **Nanolathe glow**, **Wreck glow** and **Heat distortion**.
They apply to both views and persist with the graphics preferences. Disable
all four when comparing the original appearance or measuring their cost.

- **Wreck heat:** emissive hot areas and optional local light, fading with
  simulation time after destruction. Track identity across wreck replacement
  and reclamation; do not attach heat to a reused object slot.
- **Weapon lighting:** brief muzzle lights, moving projectile lights and
  impact splash lights that illuminate nearby units and terrain.
- **Nanolathe lighting:** a bounded set of lights along the stream and near
  its endpoints, illuminating the builder or factory and the work site.
- **Heat sizzle:** local depth-aware distortion around hot weapons and
  smouldering wrecks, excluded from the HUD and independently disabled.

Use capped light counts and finite radii; shadowed dynamic lights and bloom
are deferred. Visibility-filter sources before collecting lights or distortion,
and prevent effects from brightening unknown terrain. Cooling uses simulation
time so pause and replay speed behave sensibly. For the proof, loading or
seeking clears transient effects rather than inventing destruction history;
a later implementation must say how a loaded match brings them back without
changing save bytes.

## Sequence and acceptance

1. The renderer seam is in place: Software and Hardware 2D's world bands,
   the card executor, and Full 3D's turned view draw through
   it, and a missing capability refuses the setting. The megamap, the fog
   passes, the HUD, the far view and `compose_overlay` do not. Prove the
   classic projection with effects disabled, and resolve visible alignment
   or occlusion errors before broadening coverage.
2. Prove constrained motion and all cursor-to-world operations; tune limits
   against representative terrain and sprite art.
3. Prove optional effects independently, including fog, pause, reset and
   renderer fallback. Compare frame cost with the same scene and effects off.
4. Only then plan production coverage: remaining assets, water, shadows,
   transparency, resource recovery, platform backends and settings integration.

The first production gate is classic-view parity, not a dramatic free-camera
shot. Future implementation checks should include reference captures, camera
round trips, picking on slopes, unchanged simulation digests, visibility
isolation and graphics-device failure. No production readiness or performance
claim follows from the small proofs alone.

## Running the first proof

Build the native application in Check mode, using an installed game:

```sh
OA_BUILD_TYPE=Check ./run.sh --game-dir "$OA_GAME_DIR" \
  --check-renderer-proof --snapshot local/reports/renderer-proof \
  --preferences-file local/reports/renderer-proof.conf
```

This check opens no window. On macOS it creates an offscreen Metal device
through SDL. Do not set `SDL_VIDEO_DRIVER=dummy` for the real GPU comparison:
that driver has no Metal device. A missing supported GPU returns exit 77;
other platforms currently have no proof shaders. Normal play still uses the
existing renderer. This check is available only with self-checks built in.

The native check selects a deterministic relief crop from an installed map,
prepares terrain geometry and model textures, and compares three renderers:
the existing classic rasteriser, a CPU depth reference, and an experimental
GPU path with world-space vertices, a depth buffer and alpha cutouts. The
provisional hook table selects the proof implementations; it is not yet a
public world-renderer plugin interface or a gameplay renderer setting.

The output directory contains `classic.png`, `cpu-depth.png`, `gpu.png`,
`difference.png`, `comparison.png`, terrain-only images, and `report.txt`.
The comparison panels are classic, GPU, then absolute RGB difference amplified
four times. The report separates terrain parity from scene parity. A successful
exit requires exact terrain RGB agreement; it does not imply full-scene parity.
Device creation and readback timing is reported separately from steady-state
frame cost, which this experiment does not measure.

The classic reference is the engine's existing rasteriser, not a capture of
the base game. The terrain mesh deliberately keeps painted
coordinates; alignment to the simulation's actual heightfield and correctness
from other angles remain to be established. Model shading, classic polygon
edge rules, shadows, animation, water and fog are not covered by this small
scene. These gaps must be resolved before calling the renderer visually
indistinguishable or enabling it in gameplay.

### First measured result

On the local Metal device, the Greenhaven crop at (4608, 2944), with heights
80 through 222, an ARM Flash, its wreck and the `blaktree` sprite produced:

| Comparison at 640 by 480 | Changed RGB pixels |
|---|---:|
| Classic terrain versus GPU terrain | 0 |
| Classic scene versus GPU scene | 837 |
| CPU depth scene versus GPU scene | 43 |

These counts describe this installed-asset fixture, not general parity. The
visible scene differences concentrate on the models; the next investigation
should isolate model edge coverage, texture interpolation and depth ordering
before expanding the renderer. The 43 CPU/GPU differences also need resolution
before the CPU raster can serve as an exact reference for the GPU. Base-game comparison remains outstanding. The live camera below extends
the proof, with separate input and visibility checks.


## Interactive Skirmish preview

With Allow Full 3D Mode enabled, the renderer draws the current match's terrain, visible units,
wrecks and sprite effects. Start the normal application, then choose Skirmish:

```sh
OA_BUILD_TYPE=Check ./run.sh --game-dir "$OA_GAME_DIR" \
  --hardware-acceleration=full
```

The initial view uses the existing renderer. Option+primary-click-drag
orbits within 45 degrees of yaw and 20 degrees of elevation change;
Option+Shift+primary-click-drag pans. Option+U toggles the wider camera
range, and Option+R restores classic orientation and normal play. These
controls work with Mac trackpads; other platforms use Alt instead of Option.
Alt/Option+middle-drag also orbits; middle-drag pans when middle-click pan is enabled.
F2 (Fn+F2 on Macs with media keys) opens the menu. With “Escape opens the game
menu” enabled in Settings, Escape opens it after cancelling any active command
or selection. Ordinary selection, box selection and unit commands
use the rotated camera's visible unit geometry and terrain intersection.
Selection bounds and building footprints are projected into that view.
Mouse-wheel and fractional trackpad scrolling zoom around the terrain point
under the pointer. Unlocked Camera allows wider angles without changing the
starting orientation. Reset returns to the classic renderer while preserving zoom.
Hold Shift to show projected order paths, range rings and queued build sites;
a queued site's box is two colour bands on each side, as in the classic view,
each as thick as the build outline at the zoom and at least as many pixels as
the window's rows are of the game's 480, so that it is not a hairline on a
tall window or a zoomed-in view;
queued build-site dragging follows the rotated view. Backtick toggles health
bars at the projected unit positions; squad digits also follow the units. A
unit counting down to destroy itself carries no number, as in the original:
its owner hears the count. A complete building ghost remains incomplete. Returning
to the menu discards the camera orientation. The saved Unlocked Camera setting
applies when the next camera gesture begins.

Low surface features, such as metal spots, follow the drawn terrain
triangles as decals; standing sprites such as trees remain upright. Fog
brightness blends across the mapped side of visibility boundaries, while
unmapped cells remain black and hidden units stay excluded. Unit shadows
take the shape of the cached silhouettes, laid onto the terrain.
Ground structures level the rendered terrain beneath their gameplay footprint,
and beneath their model's base piece where it reaches past the footprint, to
their placement height, with a small separation beneath floor plates and
a one-cell transition to surrounding terrain. A base piece whose floor plates
lie below the placement height, as the Arm aircraft plants' do, takes the
ground down below its lowest corner, by up to a map pixel, so that the
terrain hides no part of the base at any angle; other pieces sunk into the
ground stay covered. Ground decals and shadows follow
that foundation. Placement previews show the same leveling; simulation terrain
and model positions remain unchanged.
The terrain crop follows the viewport across the full terrain height range.
Foundation leveling queries nearby footprints through spatial bins rather
than comparing every terrain vertex with every building.

The live model geometry uses the same interpolated presentation poses as
the classic view, including piece movement. Construction particles retain
their spatial positions and glow green; units under construction emit green
light, and nearby model surfaces receive a bounded contribution from visible
construction particles. Shared local lights also illuminate the rendered
terrain and units in either view; a full bloom pipeline remains deferred.
Construction emission and glow gently pulse by 15 percent over two simulation
seconds, freezing when paused. The glow fades as the unit finishes and obeys
the Nanolathe glow intensity in both views.

Most units and 3D features are drawn on the graphics card from their types'
models (`renderer_live_models.hpp`). Each type's polygons, its pieces in a
unit's order, are made once into triangle corners that stay on the card, and
its vertices as loaded stay there too; each frame the processor sends every
model drawn on the card its pieces' records, the turns and moves its
vertices were last placed by, and the card places each vertex through its
piece and each parent up to the root before anything reads it
(`card_transform_compute.glsl`), in 32-bit words exactly where the processor
placed it: the game's piece turns round at every turn and level, so no
matrix gives them. Models of a type whose records are the same share their
placed vertices. A model whose vertices were taken while its unit was
planned, before its instance could place them again (a unit carried or
carrying), and one never placed, send their vertices as the processor
placed them. With them go each piece's first or running texture frame, the
atlas places of the textures its team draws, and the faces it shows, in their
order; `live_model_vertex.glsl` gives the scene's fragment stage, and the
lights' surface, what those vertices would have given it. The frame's other
vertices are drawn in their order with the models' runs among them, so the
picture is the one the processor's vertices draw, to the byte, and the pick
tests a model's triangles where they would have lain among the frame's. The
pick projects the frame's vertices on the drawing threads while the card
draws, keeping the kept ground's from the frame before while it and the
camera stay, and passes over each block of 32 triangles, and each model drawn on
the card, whose bounds cannot hold its point; a sliver, which its test may
take past its own bounds, is always tested.

The units' shadows are cast on the card from the same models
(`live_shadow_cast_vertex.glsl`), into a map spanning the part of the map the
frame shows as the game paints it (a row down is half a pixel up), a texel a
map pixel: a unit casts the pieces its cached picture holds, without its walls
of the image key, laid as the game lays the picture, `shadow_offset_x` right
of it at the ground's height under it; a building casts its cached pieces
sheared a quarter across and up, with its picture where it stands taken out;
the part of a unit under the water, or of a digger under the ground, casts
none where its picture has a depth plane. As the game's picture does, each
corner keeps its whole pixels from the model's place, and a face whose corners
run anticlockwise as laid, as a model's underside does, casts nothing. Each
shadow takes a texel's light once, at the frame's shadow level, and
overlapping shadows darken it again, as the game's decals did. The frame's ground is then drawn again where the
shadows lie among its vertices (`live_shadow_fragment.glsl`), a twentieth of
a pixel above it as the decals lay, darkened by the map, its samples taking
the map each at its own place. The processor reads no unit's picture for its
shadow, and lays no decal for it; an aircraft's soft shadow, which lies on the
water under it with a soft edge, and the shadow of a model whose type the card
cannot hold stay decals laid from the picture. A
model under construction, cloaked or under the debug overlay, reflected in
the water, shaded as a building or lit by nanolathe particles, and every model
where the card leaves the lights to the processor or has none of this yet,
stays in the frame's vertices.

Visible shots produce coloured muzzle, projectile and impact lights. Shot
events are captured before retirement, including shots that last less than
one tick; explosions without a weapon event use warm splash lighting.
Ground-level explosion sprites keep their camera-facing shape and clear the
rendered terrain, including slopes and leveled foundations. Transparent frame
padding does not raise them; airborne explosions and projectiles keep their
altitude. Ground flash masks remain draped over the terrain.
Newly observed wrecks cool over 900
simulation ticks, fading from orange toward red. Existing wrecks loaded from
a save start cold. Wrecks and hot weapons can distort nearby battlefield
pixels; selection markers and HUD elements are drawn afterward. The 3D view
adds its lights and heat on the graphics card, after the scene and before the
picture is read back. The card draws the frame's triangles a second time, one
sample a pixel whatever the anti-aliasing, keeping under each pixel's centre
the nearest face opaque to the lights (its opacity, and its texel's alpha
times it, at least one half) with its camera depth and fog; translucent faces,
such as smoke, hide nothing from the lights. A pass over the picture then
adds each light to the pixels of the tiles it reaches, 32 pixels a side, in
the order and at the strengths the processor composes them
(`renderer_effects::compose`): depth limits a light's reach and keeps glow and
heat off what stands in front of it, and fog lessens it. A card without the
float targets and textures this needs leaves the lights to the processor,
which finds the same surfaces by a raster of its own after the read-back.
Classic rendering has no depth buffer, so its effects use screen-space
falloff and visibility masks rather than physical occlusion. Neither path
casts dynamic light shadows. Source counts and radii are bounded.
While photo mode has depth of field or haze on in the turned view, one more
pass reads that same depth. It runs after the lights, over the picture the
lights left, and only for that photo and for the turned preview. Play's
frames do not run it, and neither do the director's. Depth of field keeps
the ground under the middle of the window and blurs a pixel by how far its
depth sits from that point, past a sharp band. Haze mixes a pale colour in
by that depth, stronger farther from the camera. A pixel with no surface in
view, ground the player has never seen or the void past the map, keeps its
black: neither cue changes it, as no light reaches it. The blur reads the
picture unchanged, before grain and the frame. A photo that asks while the frame
has no weapon lights still draws this depth, so the cues have a depth to
read. The blur grows with the photo's size. A card without the float
targets the lights need keeps no depth: the panel does not offer the cues,
and the processor does not draw them in the card's place.
The four effect intensity sliders run from 0% (off) to 200% in 10% steps.
100% preserves the standard appearance; intensity does not alter source
lifetime, light radius or construction progress. Heat distortion increases
its maximum sampling displacement from two pixels at 100% to four at 200%.

Classic Full acceleration retains its GPU renderer and applies effects to
its battlefield before overlays. This currently requires a synchronous
readback and upload of the area reached by visible sources, including the
heat sampling border. Its frame cost still needs evaluation in large battles. With all four effect intensities at zero this
extra pass is skipped.

Terrain debug commands, including `+contour`, use projected terrain cells.
Their overlays are restricted to visible terrain pixels so they do not paint
over units. Order markers remain overlays, as in the classic view.

| Setting | Live 3D behaviour |
| --- | --- |
| Enhanced anti-aliasing | Takes the level's samples across each pixel of the whole 3D battlefield, then averages them on the GPU before readback: a 2x2 of them by the card's 4x multisampling, where it multisamples the colour and depth formats 4 times, and the rest by drawing the battlefield larger and box-filtering it. The factor drawn larger is lowered when needed to fit a 4096-pixel target edge; multisampling needs no larger target, so a frame too wide for 2x2 supersampling is still multisampled while its samples fit the largest supersampled target's 4096 by 4096. Each multisampled sample takes the atlas at its own place for sprites, models, effects, map features and ground texels larger than a pixel, so keyed and texel edges are smoothed as a supersampled frame's are. A card without 4x multisampling supersamples the whole factor. This differs from classic per-unit supersampling. |
| Unit, vehicle and feature shadows | Uses the existing graphics flags and shadow level. |
| Mapping and line of sight | Uses the match's visibility data, with a smooth visual boundary. |
| Dithered fog | Uses the classic grey palette for mapped-but-unseen terrain; live boundaries remain smoothly interpolated. |
| Smooth motion | Uses the existing presentation fraction for model movement and animated pieces. |
| Gamma | Uses the existing presentation conversion. |
| Classic model shading | Buildings drawn from their picture take the classic shade rows, the bright page above the unlit row and the shade table's colours, as the classic Full view shades them; mobile units and moving pieces stay unshaded, as there. A pictured unit's polygons of the image key, the walls that hide its pieces below the ground, draw nothing: the terrain hides those pieces. |
| Cloak blending | A cloaked unit, or every unit under the debug overlay, is drawn at half opacity, as the classic view blends its picture, after the opaque scene so that its depth hides nothing behind it, and stays pickable. Its own faces blend one by one, where the classic view blends its whole picture once. |

The preview draws through SDL's GPU interface on Metal or Vulkan: SDL
chooses Metal on Apple systems and Vulkan elsewhere, and `SDL_GPU_DRIVER`
names one. Each stage is written once, in Vulkan's GLSL, in
`src/totala/app/shaders/`; `tools/make_live_shaders.py` compiles it to SPIR-V and,
through SPIR-V, to Metal shading language, in
`src/totala/app/renderer_live_shaders.inc`, which is committed, so the build needs
no shader tools, and the `live-shaders` check makes it afresh where the
tools are installed. Windows's own graphics interface has no form yet: on
Windows the preview needs a Vulkan driver. On a Mac, Vulkan through a translation layer such as
MoltenVK runs the SPIR-V for testing:
`SDL_GPU_DRIVER=vulkan SDL_VULKAN_LIBRARY=/opt/homebrew/lib/libvulkan.1.dylib`.
It reuses its device,
pipeline, atlas and frame buffers. In the game's window the picture stays on
the card: while the view shows, the window presents through SDL's GPU
renderer made on the device the view draws on (SDL 3.4 and later, where the
window's own renderer is Metal, D3D11, D3D12 or Vulkan), the processor
paints the selection, health bars, text and the rest over the battlefield on
an overlay canvas, and the card adds the canvas, and what the painters would
have done to the picture under it, before the window draws it. Nothing is
read back and the processor does not wait for the card. A check, a director,
a screenshot, a film frame and a painter that reads the picture in a way the
card does not make read the frame back as before; so does a window whose
renderer is OpenGL or SDL's software renderer, or an SDL before 3.4.
Performance is provisional. The live path omits the unused classic battlefield raster, and
adds its lights on the card; where the card cannot, the processor's
visibility raster visits only the rows and columns the effects reach.
Zooming out reduces fog subdivision, merges planar terrain cells, and fades
subpixel decals and particles. Small light footprints fade out; heat distortion
fades sooner as its pixel displacement becomes imperceptible.
A frame whose terrain needs more tiles than the atlas holds at full detail,
as a low or zoomed-out view of a large map does, packs the tiles nearest the
camera at full detail and the rest at half, a quarter or an eighth of their
pixels; a frame whose tiles fit keeps them all at full detail. Far out over a
large map, the ground is drawn from every second, fourth or eighth height
sample when its triangles would pass the frame's limit. A frame whose units,
scenery, shadows and effects alone are more than the atlas holds packs them at
half their edges, or a quarter, over the same places, and at full size again
once the camera has moved and come to rest where they fit. A size refused to a
camera at rest, or a larger one, is not tried again for about a minute, unless the
view then draws a quarter less, since trying it is a pause the player sees. A camera
at rest empties the atlas to pack it afresh, but it first counts out the places of
what the last frame drew, so that a size or a share of rows that cannot hold it is
passed over before anything is written. A frame that still
needs more room than the renderer has goes back to the last camera drawn, so a
turn or a zoom stops there, and the game says so once with the reason; only a
failure of the card puts the classic view back.
Terrain minification blends averaged texture levels, with each tile clamped to
its own texels. Level selection uses output pixels independently of the
anti-aliasing factor; sprites retain nearest sampling.
Multisampled, a fragment is shaded once a pixel: the atlas is taken at each
covered sample's place (found from the pixel's centre and the coordinates'
change from pixel to pixel, which the camera's affine projection makes
exact), the sample mask leaves out samples a keyed texel leaves clear, and
the light and colours are taken at a point the triangle covers.
Terrain vertices use the gameplay world height grid. Their artwork is sampled
at the original projected map coordinates, splitting triangles at texture tile
edges. Ground features retain their canonical world anchors. Effect sprites
face the camera at their actual altitude. Light-table flashes
are translucent terrain decals, approximating classic relighting. Construction
starts with polygon-edge nanoframes, then fades in textured faces as work
finishes. Some projectile and effect types remain incomplete, and textured
faces are drawn as triangles rather than as the classic view's strips.
Oblique views expose stretched artwork on surfaces missing
from the original painted view. The rotated view does not meet the classic
parity gate.

The windowless live check starts an actual Skirmish and exercises orbit,
selection, menu keyboard navigation, release of camera drags across menus,
terrain picking, orders, pointer-anchored zoom, queue overlays,
contours, projected health bars, interpolated movement, factory build subjects,
construction particles, coloured light on terrain, advancing simulation,
unlock, exact classic reset, both zoom limits, a low unlocked view at the
furthest zoom, recovery after GPU rejection and target resize:

```sh
OA_BUILD_TYPE=Check ./run.sh --game-dir "$OA_GAME_DIR" --check-live-renderer
```

Use the native video driver for this check; the dummy driver cannot create
a GPU device. An unavailable backend returns 77, while rendering failures
fail the check. The module checks separately cover camera projection, live
scene visibility and atlas invalidation, and persistent GPU resources.


## Inspecting weapon effects

For a short automatic battle, use the existing [battle showcase](../capture.md):

```sh
OA_BUILD_TYPE=Check ./run.sh --game-dir "$OA_GAME_DIR" --skip-intro \
  --hardware-acceleration=full \
  --showcase skirmish-battle --combat 8
```

It starts armies automatically and runs for about one minute. Orbit using
Option+drag while they fight. The showcase adds its busy-combat units too,
so `--combat 8` is the main army size per side, not the total unit count.

For a controllable test, start a normal two-player Skirmish. Point at open
ground, open chat with Enter, type `+armstump 0`, and submit. Point nearby
and enter `+armstump 1` to create an opponent. Select your tank and order
it to attack the other tank. `+nowisee` removes fog for inspection; enter
it again to restore the visibility switches. These are existing
[cheat commands](../cheats.md), available in single-player Skirmish.

This exercises the weapon animation, supported projectile/explosion art
and wrecks that the preview currently draws. Some projectile types are
still missing. Use the four Graphics switches to compare the shot and
impact lighting, cooling wreck glow and heat distortion in either view.


## Vegetation beyond a single sprite

For trees and animated plants, directional billboards are a promising next
proof, not implemented by this branch yet. Preserve the supplied sprite at
the exact classic view. For the constrained camera, first author front-left
and front-right views around that sprite; a fully unlocked camera can use
eight azimuth views and additional elevation rows. Animated plants need
the same directional coverage for each animation frame.

Where the installed asset has only one view, extra views cannot recover
hidden surfaces automatically. A small authored mesh or estimated-depth
volume can provide them, with the original front image kept as the visual
reference. Simply extruding the alpha silhouette into voxels gives thickness
but invents the unseen shape and side colours. This may suit rounded plants
better than thin branches.

The general method is an image-based impostor: substitute suitable images
as the viewpoint changes. See NVIDIA's [True Impostors](https://developer.nvidia.com/gpugems/gpugems3/part-iv-image-effects/chapter-21-true-impostors)
for a depth-aware extension. A useful bounded proof is one tree and one
animated gasbag, comparing the original view, constrained orbit and an
unlocked orbit before building an asset conversion pipeline.
