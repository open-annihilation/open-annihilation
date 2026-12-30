# Shared model pipeline

Use `oa/present/model_pipeline.hpp` and target `oa-present-model-pipeline`.
The namespace is `oa::present::model_pipeline`.

One pipeline draws every game's models. A game says how its models differ
through `oa::present::ModelPolicy` in its `GameRenderProfile`: which normal
a lit face takes its shade row from, the ambient row, and the light and its
scale. What both games do alike, such
as how a vertex is projected, how far a shadow leans, the order of a piece's
faces, how an image's bounds grow and how its two planes lie in storage,
lives here once.

`oa/present/model_pipeline/ground_shadow.hpp` provides `ground_shadow`, the
coverage and position of the shadow cast by a cached model image.

| Function | What it does |
| --- | --- |
| `project_screen`, `project_fixed` | project a posed vertex, whole units or 16.16; the 16.16 form reduces its input and projects through `project_screen` |
| `face_normal` | a face's unit normal from its first three corners |
| `shade_row` | a lit face's shade row under the policy |
| `sort_piece_faces` | selection first, then by mean height, heights travelling with faces |
| `Bounds`, `frame_of` | extremes of projected vertices, and an image's size and hotspot; `Bounds` starts at the origin or empty, as the caller asks |
| `two_plane_size` | whether two planes of a size fit; their layout is `drawing::create_two_planes` |
| `build_texture_index`, `find_texture_sequence`, `fold_texture_name` | one texture index over a game's loaded GAF archives: sequences in load order with one-based links, a folded name kept by its first archive, and each sequence's team flag from the profile's `team_sequence` |
| `classify_texture_binding` | a face's binding from its sequence's frame count and team flag: empty, single, animated or team |
| `step_cursors_last_first` | steps registered animation cursors, last registered first |
| `draw_mesh` (`model_pipeline/mesh_raster.hpp`) | the processor's drawing of a posed model's faces (`scene::MeshModel`, `scene::MeshPiece`) into an index plane and a depth plane, over the shared spans of `oa/present/drawing`: coloured faces, stretched, running and team pictures, and a graphics pack's faces by their own coordinates |
| `index_picture`, `PaletteMatch` | a graphics pack's picture as a game's palette indices: the nearest index that is neither of the policy's keys, a cut-out texel the texture key |

`draw_mesh` is the one raster for a model a graphics pack gives, in both
games' Software and Hardware 2D. A game passes its `ModelPolicy`, the shade
table of the draw's colour set, the draw's team and its own projection of a
point; nothing in it names a game. Total Annihilation calls it from
`build_model_image` and `build_shaded_model_image`
(`src/totala/present/model/src/model_draw.cpp`) for a model marked
`scene::MeshModel::from_pack`, and keeps its own raster for its own models.

Each game's own records stay in its own module. Its drawing code gathers
its vertices, normals and faces into these functions and draws what they
give back; the selection-quad pick, the cached and moving layers and
double-size pictures stay with the game that has them.

Posing and the face visit stay with each game, because their records and
rules differ. Both games pose before they project, with the same flip in
the projection (`x`, `-z - (height >> 1)`): Total Annihilation's model
runtime poses a piece's vertices into `PieceState::transformed_vertices`,
Kingdoms' `render_build_object_rotation` poses its private points. The
visits differ in what they skip: the shared image builders walk a piece's
primitives from its first drawn one and draw each of them, lighting by
the mean of the face normals at a corner; Kingdoms' `walk_faces` walks
pieces last to first, keeps only the layer it draws (cached, moving or
shadow), drops the selection face, and its picture path culls faces that
face away while a recorded frame keeps every face. What the visits
share — projection, the face normal, the shade row, the face order and
the bounds — is this module.

## What a posed model covers

`cover_model` gives the pixels a posed model's faces fall on, as its body
or as the shadow it leans on the ground, from the pieces a recorded frame
holds (`scene::MeshPiece`). Every face of a shown piece counts, whichever
way it faces, and its edges are walked as `draw_mesh` walks them. A game
that keeps its own pictures of a model's shadow and of the glow over its
construction uses the cover for a model an installed graphics pack gives,
which has no such pictures.
