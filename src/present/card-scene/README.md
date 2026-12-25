# The Full tier as a shared card backend

The stages that turn one frame's draws into a card command list, for the
top-down default view every game shares. A game's planner fills a
`scene::Frame` (see `src/present/scene`), its runtime hands the stages the
frame and the values of its `GameRenderProfile` the stages read, and
`src/app/card`'s executor runs the command list the stages build.
`BattleStage` holds what every game keeps for that: the pages the sprites and
models are placed on, and the order a frame's draws are handed to the stages
in. A game that draws something of its own among them, as Total Annihilation
draws its water, hands it a `SceneHook`. No stage
reads a game's world, its loaded models or its runtime. The rules of sight,
turns, fragments and palettes it calls still sit in Total Annihilation's
modules, each listed in `tools/layout-baseline.json`.

Target `oa-present-card-scene` (`oa::present::card_scene`):

| Header | What it holds |
|---|---|
| `oa/present/card_scene/battle_stage.hpp` | one battle's pages, and the order its frame's draws reach the stages |
| `oa/present/card_scene/materials_stage.hpp` | an installed graphics pack's pictures of a battle: its faces, sprites and ground, by the names the frame carries |
| `oa/present/card_scene/function_test.hpp` | what a renderer must draw correctly before a battle is drawn on it |
| `oa/present/card_scene/runtime_full.hpp` | what the sprite and model stages share, their inputs and counts |
| `oa/present/card_scene/full_fog.hpp` | the fog of war on the card: greyed, dithered, black and Classic passes |
| `oa/present/card_scene/full_terrain.hpp` | the terrain stage: levels, quads, truecolour pictures and water art-motion, from an atlas built from a TerrainSource |
| `oa/present/card_scene/full_effects.hpp` | the effects pass over the world the card drew |
| `oa/present/card_scene/full_supersampling.hpp` | how a frame is drawn through the world target and reduced, and the target both games' battles make for Enhanced anti-aliasing (`src/world_target.cpp`) |
| `oa/present/card_scene/full_plane_orders.hpp` | the order a model's planes draw in |
| `oa/present/card_scene/full_polygon_shape.hpp` | a polygon's shape on the card |
| `oa/present/card_scene/frame_turn.hpp` | a turn of the frame's as the model runtime takes it |
| `oa/present/card_scene/body_lod_geometry.hpp`, `body_lod_counts.hpp` | the simpler bodies of distant models, and their counts |
| `oa/present/card_scene/renderer_model_shading.hpp` | the bands of shade rows a lit face is cut into |
| `oa/present/card_scene/renderer_aircraft_shadow.hpp` | how soft an aircraft's shadow is |
| `oa/present/card_scene/renderer_water_appearance.hpp`, `renderer_water_shading.hpp` | the water's look over what lies under it |

The last four rows hold rules the turned views and the water share with the
stages. A caller that needs only a header links
`oa-present-card-scene-includes`.

The terrain stage (`terrain_stage.cpp`, `oa/present/card_scene/full_terrain.hpp`) draws the quads of an atlas built from a `scene::TerrainSource`. `app-full-terrain` checks it.
A wreck, a heap or another 3D feature on dry ground is drawn from above as the
picture its game makes of it, smoothed from one twice the size
(`Emitter::scenery_image`), so that a heap's small faces look as they do in
Software. Its faces are drawn under a graphics pack, in the water, in a turned
view and with Enhanced anti-aliasing. `test_scenery_image` checks it.

`MaterialsStage` answers for a face's texture name, a sprite's
`scene::PictureName` and the terrain source's name. A game that names none
draws its own pictures, as does a frame with no pack installed. Total
Annihilation's battles read a pack through their own stages in `src/totala/app`.

The tests under `tests/` need no game. `app-full-sprites`, `app-full-models`
and `app-full-effects` hold the stages to Total Annihilation's own pictures,
so they stay with it in `src/totala/app`. `kingdoms-app-renderer-ladder` and
`kingdoms-app-card-models` hold them to Kingdoms' in `src/kingdoms/app`.
