# What a game tells the shared backends

The rules by which one game's pictures differ from another's, and the battlefield's draws of each frame.

Target `oa-present-scene` (headers only):

| Header | Type | What it holds |
|---|---|---|
| `oa/present/scene/render_profile.hpp` | `oa::present::GameRenderProfile` | what holds for a whole match |
| `oa/present/scene/frame.hpp` | `oa::present::scene::Frame` | one frame's draws, in the order they draw |
| `oa/present/scene/sight.hpp` | `oa::present::scene::FogOptions` | when a view shows a sight cell in sight, greyed or neither |
| `oa/present/scene/between_ticks.hpp` | `oa::present::scene::blend_fixed` | a place part of the way from one tick to the next |

## The profile

Total Annihilation fills it in `src/totala/app/ta_render_profile.cpp`, and its runtime hands it out with `Runtime::render_profile` and `Runtime::picture_colours`. Kingdoms fills it in `src/kingdoms/present/scene/src/render_profile.cpp`, and its match gives it the palettes.

### What belongs in it

A member is in it when two games answer it differently and a shared backend reads the answer. Three kinds of fact are left out:

- what every game does alike, such as how a model is projected, how far its shadow falls or that a shadow takes half the light: a constant of the backend that draws it;
- what differs from draw to draw, such as whether a unit is lit, casts a shadow or is under construction: a field of the draw;
- what the player chooses, such as the fog's edges: a setting.

A member arrives with the first backend that reads it.

### What a game fills

`colours`, with a palette for every `PictureUse`. It is asked for one kind of picture in one colour set. The set is the one the planner chose for the draw. It is neither the owner nor the team's colour: a game whose sides each have a palette numbers its palettes, and a captured or scenery model keeps the one it names. A game with one palette returns the same tables for every use and set.

`ColourTables` may leave a table out: without `shade` a lit model is drawn unlit, without `light` no explosion flashes, and without `gray` ground out of sight is drawn as it is (`write_gray_palette`).

`model` is the models' light and its scale, which normal a lit face takes its shade row from, the ambient row and the index a model texture leaves out (`texture_key`). The fill index of a model image joins it with its first reader outside each game's own drawing code. The shared model pipeline (`oa-present-model-pipeline`) reads it. Left alone there is no light, so a game with lit models sets it. `fog.unexplored` is the colour of ground never seen, black when left alone.

`minimap` (`oa/present/scene/minimap_source.hpp`, `oa::present::scene::MinimapSource`) is the game's map picture and radar colours for the shared radar compositor, `oa/present/drawing/radar.hpp`. `place_radar_picture` asks it for the picture, fits that to the panel and hands both to the game's own scaling step. Its palette indices are ground never seen, a pixel with nothing on it and a shot's dot; the game keeps them current. Null: no minimap. Contact marks are not here: each game draws its own sprites through the compositor's draw step.

`terrain` (`oa/present/scene/terrain_source.hpp`, `oa::present::scene::TerrainSource`) is the map the terrain atlas is built from: 32-pixel cells, each a picture and a place in it, the picture's palette indices, a height at a map pixel, and the map light. A null light, or a light that is off, means no sun. Null terrain: the game has no ground. Total Annihilation fills it from its tile map in `src/totala/app/ta_terrain_source.cpp`, and `Runtime::render_profile` binds the match's map.

`cursors` (`oa/present/drawing/cursor.hpp`, `oa::present::CursorSet`) is the game's cursor frames and hot spots: one frame of one cursor as palette indices with coverage, or as 1-5-5-5 samples with a colour key. The game chooses the cursor and steps its animation; the set keeps no clock. Null: the game has no cursors, and the system's own pointer shows. Total Annihilation fills it in `Runtime::load_game_cursors`, and `Runtime::apply_hardware_cursor` reads it for the system's pointer.

The game owns the profile and everything it points to, for as long as a match draws with it. It changes them only between frames.

## The frame

A game's planner works out a `Frame`, and the backend draws `draws` from the first to the last, each over the ones before it. `Draw::kind` says which list holds the draw and `Draw::index` where in it. The backend changes nothing, and whatever a draw points at stays valid until the planner clears the frame.

Total Annihilation plans `oa::app::WorldDrawList` (`src/totala/app/world_draws.hpp`), which is a `Frame` with what its own rasteriser needs besides. Kingdoms' walk records `oa::kingdoms::present::scene::KingdomsFrame` (`src/kingdoms/present/scene`), which adds what only its 16-bit device draws. A shared backend takes a `const Frame&` and never names a derived type.

- Colours are red, green and blue of 8 bits. A game whose colours hold 5 bits each widens them and gets the same ones back.
- A 16-bit colour's sixteenth bit does not survive that, so a game whose rasteriser reads it sets `marked` on the square, the particle or the line.
- `view` says which part of the map the frame shows, at what scale, and which of its pixels show the world. The frame names no buffer: each backend is handed the one it writes, in that backend's own format.
- A model (`MeshDraw`) is its posed pieces and the faces of its type (`MeshModel`), with what its game settled about it: whether it is lit, how it is being built, what shadow it casts. `image` is the picture the game's own rasteriser keeps of it, if it keeps one. A model's pieces lie in `mesh_pieces`; `pieces_of` finds them. `cover` is there for a unit turned to stone or ice, whose every face shows the one picture. `glow` is colours laid over the pieces marked `piece_glows`, whether or not they are drawn, for a camera that can turn. `piece_still` holds a running texture at its first picture on the pieces marked `piece_cached`.
- A picture (`SpriteDraw`) is `frame`, palette indices in the colours `use` and `colour_set` name, or `packed`, 16-bit texels with colours of their own. `opacity` is there for a picture that fades; one without it is copied. One marked `worn` is a model's `glow` as seen from above, which a turned camera passes over.
- `fog` is drawn over the first `fog_start` draws, which are all of them unless the planner says otherwise. Without `tiles` the frame has none; without `shapes` the edges of the fog fade instead of following the game's cut-outs.
- A line has the places of its two ends in the world where its game knows them (`LineDraw::world`), and a square has an entry in `spatial_particles`. A camera that can turn leaves out a line, a square or a picture without one.
- `commit` and `commit_always` are where a rasteriser that draws models in a working picture of its own writes it back. A backend without one passes them over.

A member arrives with the first backend that reads it.
