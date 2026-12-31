# Kingdoms' battlefield as a recorded frame

The battlefield's draws of one frame, their drawing on the game's 16-bit device, and the rules of the game's pictures for the shared backends.

Target `oa-kingdoms-present-scene`, umbrella header `oa/kingdoms/present/scene.hpp`:

| Header | What it holds |
|---|---|
| `oa/kingdoms/present/scene/frame.hpp` | `KingdomsFrame` and the recorders that fill it |
| `oa/kingdoms/present/scene/replay.hpp` | the device's drawing of a frame |
| `oa/kingdoms/present/scene/terrain_source.hpp` | `TerrainBinding` and `bind_terrain_source`, a map as the shared `oa::present::scene::TerrainSource` |
| `oa/kingdoms/present/scene/materials.hpp` | the names a graphics pack gives a map and a frame of a sequence by |
| `oa/kingdoms/present/scene/render_profile.hpp` | `KingdomsRenderProfile`, the game's `oa::present::GameRenderProfile` |

## The frame

`KingdomsFrame` is the shared `oa::present::scene::Frame` (`src/present/scene/README.md`) with what only the 16-bit device draws yet. The walk of the battlefield records into it in the order the game draws, and the replay draws it in that order.

- `ground` holds the terrain's rectangles, which lie under every draw.
- `draws` holds the pictures, lines and points, the rings and bolts, the models and shots, and a `commit` for each rectangle of `layers`: a model's picture or a shot's. A health plate is a picture like the others (`record_plate`).
- `shroud` holds the fog's rectangles, and `fog_tiles` the same fog as the tiles a card draws (`record_shroud`). Both reach `fog_beyond` sight cells past the view, for a picture between two ticks. `fog_start` says how many draws lie under it.

A picture is recorded a leaf at a time, by the same walk that draws it (`core::ui_hud_draw_scene_node`), so the frame holds the blend that walk settled on for each leaf. The match keeps a `LeafPicture` for each at a fixed address, and `SpriteDraw::key` is that address.

A line or a point keeps the mark of its colour's highest bit. The device draws no point without the mark, and tests a point against the clip before it drops the fraction of its place, so the recorder does both. A batch comes in map pixels from the camera. A line stays in them as the shared record's `selection_line`, which a backend draws at the view's scale; the squares of points and the path points of rings and bolts are frame pixels, so the recorder writes them at that scale.

The effects both games draw go to the frame through the shared effect draws (`oa::present::effects::dispatch_effects`, `src/present/effects-shared/README.md`), so one function writes a puff of smoke, a flame, an explosion or a wake pixel for either game. A picture whose `SpriteRequest` says `effect` hands each leaf over with the mix the walk settled on: a half mix, a fade, or a copy. A point the device would draw is handed over as a square of one pixel, and the frame keeps its place in the world beside it (`spatial_particles`), which the visit passes to `record_lines`.

A range ring, a target ring and a bolt of lightning are the shared record's `ring` and `bolt`, with their points in `path_points`, so a backend draws them with the code it draws any game's with. `record_ring` takes the lines of a batch that the marks of orders submit: a ring is a run of lines of one colour. `record_bolt_step` takes the batch of one step of a bolt. It checks that the batch is the five lines the shared `draw_bolt_lines` gives for the step's two ends, and adds the step to the bolt before it when it starts where that bolt ends. It refuses any other batch, and the match records that one as lines. A path point's place in the world is the one the match hands over with the batch, which the turned view draws it at. The batch alone does not say how high a line lies, so a point without one lies on the map pixel it shows over, at height 0.

Colours are widened to 8 bits a channel by the display's own conversion, and `pack_colour` gives back every sample `widen_sample` took.

A model is recorded twice. `record_mesh` adds a `model` entry where its body draws: its pieces, whose points are copied into `points`, and the faces of its type. Its rectangles follow as `commit` entries. The device draws the rectangles, because the redraw budget lets one show an older pose than the mesh has. A backend that draws meshes passes the rectangles over. `record_shot` adds a `projectile` entry the same way. A passenger has an entry of its own, at the place the game draws it, so `carried` stays empty.

`record_shadow` records a model's shadow before the model, at its place among the draws. `record_shimmer` records the glow over a unit under construction as a picture in the side's construction colours; the device draws the `commit` that follows instead, so `shimmers` names those pictures. That picture is the unit seen from above. For a turned view the match also hands `record_shimmer` the mesh, recorded with `MeshRequest::glows`: the glow is then the mesh's own (`MeshDraw::glow`) over the pieces that picture shows, in the colours of `glow_pattern`, which the match makes once a tick, and the picture is marked `worn`. The mesh also says how strongly it covers, and that it is the silhouette of a dying unit.

The light round a burst and at a lightning's end is four white rectangles, which the device mixes in by weights that fall to nothing at the edge. `record_light` records them once more as one flash, a `lit_sprite` whose picture holds the share of white each pixel gets, for a backend that draws no rectangles. The frame's `flash_strength` is then `FlashStrength::white`. The match records it only for a card's picture, and the device passes it over.

A unit an installed graphics pack gives the model of (`MeshModel::from_pack`) has no rectangles: its `model` entry and its shadow's `model_shadow` entry are what the device draws, through the match's `PackDraws`. Its pose keeps its number from frame to frame until a piece moves (`MeshRequest::pose_revision`), so its picture is not drawn again while it stands still.

A rectangle that the mesh can stand in for names it (`DeviceQuad::mesh`). The match leaves out a body under construction, below the sea, dug into the ground or drawn as a silhouette.

## The replay

`replay_pending` draws what the device has not drawn yet: the ground, the draws under the fog, the fog, and the draws over it. The match calls it after each rectangle of `layers`, whose texture the next model writes over, and before anything writes to the display itself. `replay_draws` and `replay_quads` draw a part of a frame for the pictures made from it afterwards. Where a `model` or `model_shadow` entry is a pack's model, `replay_draws` and `replay_pending` call the match's `PackDraws`, which fills the unit's picture with the shared raster (`oa::present::model_pipeline::draw_mesh`) and lays it on the device; without one such an entry draws nothing, as every other mesh entry does. A ring is drawn a line for each pair of its points, and a bolt by the shared `draw_bolt`. All of them put the device's blend and keys back. Given a `BlendMap`, they also count what was mixed on each pixel, which is how a card's picture is compared (`docs/kingdoms/rendering.md`). Ground spots and airborne drops keep their place among the battlefield draws on every renderer. A point covers one pixel, which later pictures can cover or shade.

## The profile

`KingdomsRenderProfile` is the only place this game's picture rules are stated for the shared backends: its palettes by the kind of picture, a palette for each side's units, the model light, and which textures wear a team's colour. The colours it gives out are the file's, five bits a channel widened. A colour-vision mode does not change that palette. It recolours a team texture where its frames differ (`paint_team_frames`) and maps the indices `team_ramp` gives a graphics pack. The match gives it the palettes, the terrain source once the map is loaded, and the minimap source once it has a radar.

## A graphics pack's models

A pack names a model by the archive name of the model it replaces. `unit_model_archive_name` gives that name for a unit: `objects3d/`, the object its type names, or the unit's own name where the type names none, and `.3do`. This is the only thing the game says about packs. The lookup, the reading of the pack's model and its pictures are the shared `oa::present::model_binding::Replacements`, which Total Annihilation calls too.

A part of a pack's model that takes its owner's colour is drawn in the team's ramp. `team_ramps` reads the ten ramps from the game's own team textures, leaving out a texture that mixes metal or stone into every team's frame, then applies the colour-vision maps and orders what remains. `KingdomsRenderProfile::team_ramp` keeps them for each colour set once the match has given the profile its textures, and again when the mode changes.

## The terrain source

A map names a 256-pixel ground section and a place in it for each 32-pixel square. `bind_terrain_source` makes the sections the source's pictures and gives each square its section and place, so the shared terrain atlas and the game's own display draw from the same palette indices. Heights are the map's 16-pixel cells. The light is the sun an installed graphics pack gives the map. The owner supplies the sections: the match lends the ones its display holds, and the bare map view reads them from the files.
