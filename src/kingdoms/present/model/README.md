# Kingdoms unit and feature models

Use `oa/kingdoms/present/model.hpp` and target `oa-kingdoms-present-model`.
The namespace is `oa::kingdoms::present::model`.

| Header | Source | Responsibility |
| --- | --- | --- |
| `geometry.hpp` | `render-model-01.cpp` | Loaded 3DO trees |
| `faces.hpp` | `render-model-05.cpp` | Face order and picking a unit by its selection quad |
| `pieces.hpp` | `render-model-06.cpp` | Live pieces, script order and cached transforms |

`fs_relocate_object3d_tree` uses the shared 3DO reader to validate the file
and locate each node and face. It binds references in place and passes
each piece to `GeometryHooks::render_sort_piece_faces` after its sibling
and child trees. The owner must supply ordering before binding textures.
Coordinates remain in file orientation.

Kingdoms needs the selected face moved to slot zero and the rest ordered
by average vertex height. Even without a selection, sorting starts at slot
one. The face ordering routine is still to be implemented.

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

The model owner supplies `PieceHooks` for geometry and vertex lookup,
tree counting, point list creation, script ordering, matrix operations
and emitter destruction. The shared subtree count and script ordering
still need bindings. The module does not draw models yet.

`kingdoms-present-model` lists the three operations still to implement.
The unit tests check tree sizes, reference changes, face writeback, ordering
parameters, selection boundaries, model caching, pending names, construction
and release order, link repair, transform rounding and cache invalidation.
