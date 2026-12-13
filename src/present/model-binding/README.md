# Model binding

Binds a high-detail replacement model to the pieces a unit script moves,
so the script still moves, turns, hides and shows them. Presentation only:
nothing here writes the simulation, a saved game, or a random stream. The
picture the game presents does not ask this module anything yet, so a
match keeps drawing the shipped model.

## Entry points

Namespace `oa::present::model_binding`, header
`include/oa/present/model_binding.hpp`, library `oa-present-model-binding`.

- `bind` matches piece names to nodes of a glTF document. Names compare
  equal when they differ only by ASCII case. Each piece takes the first
  unused node of that name, in node order. Extra nodes are kept: they are
  the higher detail. One node covers one piece. An empty name matches
  nothing. A name longer than the reader's name limit is refused with
  `a piece name is too long`. Otherwise a missing name is refused with
  `the replacement is missing pieces: ` and the missing names in the
  caller's spelling, separated by a comma and a space.
- `BoundModel::draw` poses the bound nodes and rasterises a frame. The
  pose is one `PiecePose` per piece. A script offset is added to the
  node's rest translation. The script turn is applied about the piece
  origin after the rest scale and the rest rotation: the xy pair first,
  then yz, then xz. Axis 0 is the yz word, axis 1 the xz word and axis 2
  the xy word. A hidden piece's own mesh is skipped; a bound child is not
  hidden with it. An unbound node follows the nearest bound ancestor, and
  an unbound root stays shown. The frame is a software picture for a
  check, not the view the game shows.
- `model_for` chooses bytes. `Query::draw` uses the replacement when it
  is not empty, and the shipped bytes otherwise. `Query::simulation`,
  `Query::hit_test` and `Query::selection` use the shipped bytes, the same
  span the caller passed.

The module does not open files and does not parse the shipped model. The
caller passes the glTF document and the piece names.

## What a later picture inherits

Three things stay open. The ticket that first draws a replacement inherits
them.

The replacement's own hierarchy and rest translations are what a pose turns
and moves. Nothing compares that hierarchy with the shipped model's
parents, or those translations with the origins of its pieces. A model
that is pivoted or parented differently still binds, and then turns about
the wrong point.

How a file's units and axes map onto a unit's is not defined. One file
unit is taken as 65536, and a script offset is added to the node's rest
translation with no scale.

A piece that a script explodes or shatters has nothing defined to break
into.

`draw` is a check's rasteriser, the third in the tree, beside the flat
polygon fill (`src/present/src/polygon.cpp`) and the textured piece raster
(`src/present/model/src/mesh_raster.cpp`). It is not shared with them. The
flat fill draws on a display surface, and the piece raster samples a
texture onto quads. This check has only positions and a colour per piece,
and it shears the picture so a hash can see depth. Sharing would pull a
texture or a display surface into the check, or that shear and the piece
colours into the game picture. The reader supplies positions and no
normals, texture coordinates, tangents or materials, so a replacement
cannot yet be textured or lit.
