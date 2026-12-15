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

A unit definition refers to the geometry. A live unit has its own model
object and pieces, with the root anywhere in script order.
`render_store_object_angles` prints its name and stops. The module does
not draw models yet.

`kingdoms-present-model` lists the ten operations still to implement.
The unit tests check tree sizes, reference changes, face writeback, ordering
parameters, the pending names and the angle diagnostic on systems with fork.
