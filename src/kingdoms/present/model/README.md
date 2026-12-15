# Kingdoms unit and feature models

Use `oa/kingdoms/present/model.hpp` and target `oa-kingdoms-present-model`.
The namespace is `oa::kingdoms::present::model`.

| Header | Source | Responsibility |
| --- | --- | --- |
| `geometry.hpp` | `render-model-01.cpp` | Loaded 3DO trees |
| `faces.hpp` | `render-model-05.cpp` | Face order and picking a unit by its selection quad |
| `pieces.hpp` | `render-model-06.cpp` | Live pieces, script order and cached transforms |

The shared 3DO reader resolves file links and keeps faces in file order.
Kingdoms needs the selected face moved to slot zero and the rest ordered
by average vertex height. Even without a selection, sorting starts at slot
one. Ordering still needs access to whole faces and the selection field.

A unit definition refers to the geometry. A live unit has its own model
object and pieces, with the root anywhere in script order. The only
callable operation so far is `render_store_object_angles`. It prints its
name and stops. The module does not draw models yet.

`kingdoms-present-model` lists the ten operations still to implement.
The unit tests check tree sizes through the shared reader, face ordering
parameters, the pending names and the angle diagnostic on systems with fork.
