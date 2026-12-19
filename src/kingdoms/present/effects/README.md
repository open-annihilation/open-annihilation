# Kingdoms battle effects

Target `oa-kingdoms-present-effects`, header `oa/kingdoms/present/effects.hpp`, namespace `oa::kingdoms::present::effects`.

Kingdoms draws battle effects over the world: texture emitters, the world-effect list and explosion sequences, effect pieces drawn on a unit, wake pixels, flame and smoke puffs, spray, hail, circle particles and damage flames, the effect grid, and lightning.

2 routines are named and have no body yet. Routines that are not named yet are not registered. `not_implemented` prints `not implemented:` and the name, then ends the program.

The moving effects of six classes, the teleport trail, the nano spray, flame, wake, smoke and feature smoke, and the ten-layer queue and pool that hold them, are drawn by the engine's particle code, which this library does not link yet. The cloak circle and the kamikaze blast are the range-ring call; Kingdoms cannot make that call until the range-ring layout takes a direct colour.

The battle owns a node store for each emitter. Slot one is the sentinel, with room for the emitter cap after it. Flames and spray stop at the cap. Spell rings evenly space the particles that fit and choose one animation per particle from the runtime stream. Ground spots replace the oldest spots first. Spray uses the unit's blood colours and the terrain height, while damage flames run the shared animation clock. The view projects and clips flame and smoke centres. Its `SpriteHooks` resolve sequences and draw frames. Wake and smoke spawning use shared particle routines. Each smoke puff draws once from the runtime stream and starts with eight ticks when the requested period is zero.

`kingdoms-present-effects-05` checks live and free ring links, particle records, random draws, terrain impacts, picture choices and animation timing.

Each unit has a header, a source and a test. A unit whose routines are all the engine's particle code keeps its files and registers no name.

| What it holds | Header | Source | Names |
| --- | --- | --- | --- |
| Texture emitters: building one by name, copying a spray or a line of lightning, and the effect picture's colours. | `render_effects_03.hpp` | `src/render-effects-03.cpp` | 0 |
| The world-effect list, explosion sequences, effect pieces drawn on a unit, and the shared build-energy and damage-flame list walk. | `render_effects_04.hpp` | `src/render-effects-04.cpp` | 2 |
| Wake pixels, flame and smoke puffs, falling spray, spell rings and damage flames. | `render_effects_05.hpp` | `src/render-effects-05.cpp` | 0 |
| Hail and circle particles, the spray step and draw, the visible-particle draw, the effect grid, and effect copies. | `render_effects_06.hpp` | `src/render-effects-06.cpp` | 0 |
| Damage flame attachment, wake and smoke on a unit, the piece-effect dispatch, lightning subdivision, the flame, hail and circle draws, and the steam puff draw. | `render_effects_07.hpp` | `src/render-effects-07.cpp` | 1 |
| The effect queue and the emitter pool: the engine's particle code. | `render_effects_08.hpp` | `src/render-effects-08.cpp` | 0 |
| Feature smoke and steam: the engine's particle code. | `render_effects_09.hpp` | `src/render-effects-09.cpp` | 0 |
| Lightning paths, textured beams, mind-control and freeze bolts. | `render_effects_10.hpp` | `src/render-effects-10.cpp` | 0 |

Unit 07 starts a model's wake and smoke emitters, draws circular particle lists under the draw lock, blends steam frames and subdivides lightning. The owner supplies one emitter slot per kind and a buffer for 100 wake points. The view projects the wake points and draws flames, damage flames, hail and circles. Particle insertion, frame lookup and device operations need their host bindings. The shared piece dispatcher transforms a visible unit’s origin or its two endpoints. The model owner submits wakes, flames, smoke, steam and picture effects. The unit test checks the list order, vertex bytes, emitter setup, blended pixels and lightning random stream.

The battle room, the leaderboard, the campaign open and the radar are not in this library.

`kingdoms-present-effects` prints the 2 names and checks that a call ends the program and names the routine. The tests for units 04 to 09 check each unit's names.

`render_make_texture_emitter` takes one packed record from the owning effect's storage. A fresh emitter gets its operation table and, for line lightning, its owner. Copies keep the settings and restart the update countdown. The definitions loader and renderer share `pack_colours`. `render_expand_effect_picture` reads consecutive indices and writes 16-bit pixels at the surface stride. The picture references are byte offsets into the supplied storage.

`kingdoms-present-effects-03` checks the three emitter types, unknown names, short storage, the colour ramp, and picture rows with padding or overlap.

`match_emitters.hpp` starts the match's smoke and splash rings over the owner's
particle and vertex storage. `create_smoke_and_spray_emitters` takes a sentinel
from each free list, using a fresh block when the list is empty. It loads the
damage flames even when an emitter is unavailable. The match keeps the picture
cache for subsequent explosions and releases the flame table with
`data::defs_effects::reset` after the last use.

`kingdoms-present-effects-emitters` checks both rings, missing emitters and the
three damage-flame lists, including repeated and missing sequences.
`kingdoms-present-effects-emitters-data` resolves the installed flame pictures.

World pictures from script pieces use a separate ring. The match reuses slots returned by finished pictures and grows the ring when all slots are live. A missing sequence produces no picture.

The world effects use a 300-node pool and last until both the sprite and the light have finished. The match supplies the animation lists, explosion classes, build-energy particle storage and random stream. Build energy stops on the tick after it crosses its limit. Unit orders draw their effects in mask order, carrying the final position from one order to the next. A match that keeps its object names with its unit types gives the model preview its names through `object_name`. The battle display (`oa/kingdoms/ui/hud/order_marks.hpp`) draws the paths, targets and range circles the walk asks for. The effects-04 test checks these walks, the model preview, the smoke draw and the projected sprite rings. Smoke removal is pending.

The effect grid advances particles in 24.8 units and diffuses in place from the bottom up.
`render_diffuse_particle_grid` visits each emitter at most once, beginning at the saved cursor.
`EffectStore` owns the grid, pixels, name and emitter references. The owner supplies node space
for the cap plus a sentinel and as many spare references for returned nodes. Each copied
emitter takes one slot in the destination owner's table. The reference array grows in powers
of two, with its end after the last live entry. Refills use the copied line and spray
settings. The owner supplies the countdown and burst operations. Lightning receives
the resolved effect and byte plane, with endpoints inside the grid. Hail and circle particles
move in 16.16 world units. The point draws use the view's projection and the active renderer.
Build energy uses the shared particle walk for both expiration and model release. The spray step walks its drops with the shared ring walk, in list order, and returns landed drops to the front of its store's free chain.

`kingdoms-present-effects-06` checks the particle records, clipping, point order, smoke,
damage-flame picture disposal, palette edits, texture lifetime, emitter copies, lightning and diffusion.

`render_draw_lightning` projects the endpoints and draws five parallel lines per visible segment.
`render_draw_textured_beam` refreshes the muzzle on the shot, checks the view and the seat’s sight,
then draws the picture and either bolts or a rotated texture. Its clipping uses whole quotients.
`render_draw_mind_control_lightning` and `render_draw_freeze_lightning` keep the shot’s selected
index while it fits the list of foreign units, or retain a random point while the list stays empty.
The caller supplies the viewport, scratch space, match stream and drawing operations in
`LightningDraw`. The beam expands its picture in the supplied storage. Path subdivision still needs a binding.
`kingdoms-present-effects-10` checks the vertices, drawing order, shot updates and random stream.
