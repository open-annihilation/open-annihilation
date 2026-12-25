# Kingdoms unit and feature models

Use `oa/kingdoms/present/model.hpp` and target `oa-kingdoms-present-model`.
The namespace is `oa::kingdoms::present::model`.

| Header | Source | Responsibility |
| --- | --- | --- |
| `textures.hpp` | `textures.cpp` | Unit texture archives and loading progress |
| `model_cache.hpp` | `model_cache.cpp` | Packed model cache, orientation and face textures |
| `geometry.hpp` | `render-model-01.cpp` | Loaded 3DO trees |
| `faces.hpp` | `render-model-05.cpp` | Face order and picking a unit by its selection quad |
| `pieces.hpp` | `render-model-06.cpp` | Live pieces, script order and cached transforms |

`render_load_logo_textures` opens the unit textures before model setup. The
match owns one `TextureFiles` store. The archive list keeps the directory
order, excluding the team logo file. A missing file leaves a zero link.
The header count always subtracts one, even when no logo file was found.

`fs_relocate_object3d_tree` uses the shared 3DO reader to validate the file
and locate each node and face. It binds references in place and passes
each piece to `render_sort_piece_faces` after its sibling and child trees.
An explicit ordering hook can override the default before texture binding.
Coordinates remain in file orientation.

`load_unit_geometry` keeps one packed tree per case-insensitive model name.
The first load computes its height, packs the sorted tree, reverses X and Z
and binds each texture against the match archives in directory order.
One-frame textures refer to their sequence's only picture. Other textures
own an animation cursor in the face. The playback list holds byte links to
these cursors and skips player logos. The match must keep its texture files
and model cache alive for as long as any unit uses them. Pass the model's
`pieces()` to the live model operations to resolve nodes, vertices and names.

`index_model_textures` gives every texture of the archives its slot. A match
then adds the pictures of stone and ice with `add_cover_texture`, before any
model loads. `cover_texture` tells which of them covers every face of a model.
A side without the picture leaves the model its own faces.

Kingdoms needs the selected face moved to slot zero and the rest ordered
by average vertex height. Even without a selection, sorting starts at slot
one. The sort keeps equal-height faces in their order after the selection
swap. Per-face heights use the wrapped sum of the original Y coordinates.

A unit definition refers to the geometry. Each live unit owns a model
with private points. The root can be anywhere in script order. The function
`render_pick_model_piece` checks the unit's height before loading its model.
On the first pick in range, `ModelPickHooks` gives the loader the object
name or, if empty, the unit name. The definition keeps the root and new
height. The picker turns the selection quad with the unit, taking the
corners in reverse order. A point on an edge misses.

`render_build_unit_object_state` sets up the side palette, shadow and
construction effect. `render_link_piece_tree` restores links after a
piece swap, choosing the last match for a repeated geometry reference.
`render_free_model_object_state` drops emitters and releases all four
surfaces before freeing the point arrays.

`render_build_object_rotation` compares wrapped angles. A change of at
least eight steps on any axis invalidates the root. A restored piece
forces a refresh of its descendants. Its siblings keep their own cache
state. A dirty model gets a fresh basis and a stamp on every piece.

Each basis starts with the parent's axes and origin. Displacements along
X, Y and Z precede heading, pitch and bank. Each column pair is written
at single precision before the next rotation.

The model owner supplies `PieceHooks` for node, vertex and name lookup
and emitter destruction. Each node gets a private copy
of its points. The live tree is built child first, then sibling. A script
name searches forward from its own slot, ignoring ASCII case. A match
exchanges whole piece records, with their point slots, before links are
rebuilt. The module does not draw models yet.

`kingdoms-present-model` checks that no model operations remain on the list.
The unit tests check tree sizes, reference changes, face writeback, ordering
parameters, selection boundaries, model caching, pending names, construction
and release order, link repair, transform rounding and cache invalidation.

The match owns an object picture cache. At construction it records the
shimmer table. Resizing clears the old block owners before releasing the
two pixel planes and the circular block buffer. The initial record uses
one-based references. The block manager works on offsets from its resolved
base after setup. Both games lay out the two indexed planes through
`oa/present/drawing/planes.hpp`.

The scene walk in `scene.cpp` selects visible units and attached models.
`object_pictures.cpp` sizes cached layers, allocates their pixel planes
and submits uploaded layers. A layer larger than its texture uses the
same upload loop as the radar. The model owner supplies the cache plane
resolver and the tile used to bind that texture. Drawing the complete
unit still requires the body and shadow builders.

The mesh painter in `mesh.cpp` shares its projection with the scene bounds.
It visits posed pieces in reverse storage order and reads the sorted faces
from the loaded geometry. The first layer holds the cached pieces. The second
uses the running texture frames. Shadow casters use the first layer's pose
with a separate projection and a single output colour.

Projection, the lit faces' shade rows, a face's normal, the face order,
the projected bounds and the size of a two-plane picture are the shared
pipeline's (`oa-present-model-pipeline`); its layout is
`drawing::create_two_planes`. The scene's layer measures and the
projectile picture measure their bounds through the pipeline's `Bounds`
started empty. The model policy and the rule that tells a team's
textures from the others are the caller's, from the game's render profile
(`oa/kingdoms/present/scene/render_profile.hpp`); the image key is
`model_image_key` (9). This module keeps the selection-quad pick, the cached
and moving layers and double-size pictures.

A recorded frame names a model by the shared reader's own copy of it. The
first time a match draws a model, `load_source_model` reads that copy into
`LoadedGeometry::source`, with the order the packed faces took, and it stays
for the match. The types a match loads but never draws keep only their packed
tree. `prepare_mesh_model` describes each packed face once per model: the
primitive it came from, its colour, and the picture or sequence that covers
it. `sync_mesh_cursors` follows the packed cursors after the match has
stepped them. `pose_mesh` copies a posed model's pieces and points into
the frame.

Automatic shadow detail repeats every ten slots, across the range from
five up to fifteen. The redraw threshold can change independently of
the unit pool size.

`layers.hpp` coordinates the shadow, animated pieces and cached body.
The painter supplies the current display and cache. Each new picture can
evict the previous one, so the pass checks both slots again before copying
the overlap of their depth planes. Underwater colour and silhouette changes
precede optional row packing and texture upload.

`overlay.hpp` owns the order of a unit draw. Refresh decisions use the
current pose, water depth, detail settings and redraw budget. A carried
unit under construction follows its parent, while a finished one precedes
it. The painter receives the resulting requests in display order.

## A model from a graphics pack

`prepare_mesh_model` with a drawn model readies the model an installed
graphics pack gives in place of a loaded one: one `DrawnGeometry` beside
the loaded geometry, with the pack's points for each piece and a mesh for
each colour set asked for, dressed by the shared replacements. Nothing of
the loaded model changes, so footprints, selection, hits and the pieces a
script names stay the game's own.

`pose_drawn_model` gives a unit one more model state, which copies the
unit's angles and each piece's offset, turn, flags and links from the
unit's own state and runs `render_build_object_rotation` over the pack's
points. So a script that moves, turns, hides or shows a piece does the same
to the pack's piece. It is worked out again only when one of those has
changed. `pose_mesh` records that pose in the frame, and
`cover_drawn_model` gives what the pose covers, as its body or its shadow,
for the shadow and the construction glow the game otherwise takes from the
layers of its own model.
