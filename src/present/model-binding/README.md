# Model binding

Binds a high-detail replacement model to the pieces a unit script moves,
so the script still moves, turns, hides and shows them. Presentation only:
nothing here writes the simulation, a saved game, or a random stream. Full
3D draws a unit from `drawn_model` when an installed graphics pack names a
glTF model for its model (`drawn_replacement` in
`src/app/runtime_match_render.cpp`); the match keeps the shipped model.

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
- `drawn_model` makes the model a unit is drawn from: the shipped model's
  pieces, names, links and offsets, each piece holding its bound node's mesh
  after the node's rest scale and rotation, with the meshes of unbound
  descendants folded in. Each triangle copies the shipped piece's most
  common face. A piece of more than 65536 points, or a model of more than
  262144 points or 262144 triangles in all, refuses the model. The
  graphics pack standard says how an author places a model.
- `model_for` chooses bytes. `Query::draw` uses the replacement when it
  is not empty, and the shipped bytes otherwise. `Query::simulation`,
  `Query::hit_test` and `Query::selection` use the shipped bytes, the same
  span the caller passed.

The module does not open files and does not parse the shipped model. The
caller passes the glTF document and the piece names.

## What the drawn model settles, and what stays open

`drawn_model` settles pivots, units and axes for the game's picture. Each
piece turns about the shipped piece's origin, and the node's own
translation is not used, so a model pivoted or parented differently from
the shipped one still turns about the right point. One file unit is one
map pixel (65536), the file's axes are the shipped model's stored axes, and
the script's offsets move the shipped pieces as before. `draw` still poses
the replacement's own hierarchy and rest translations, as its check
records.

A piece that a script explodes or shatters still breaks into the shipped
piece's faces: the match makes debris from the shipped model.

`draw` is a check's rasteriser, the third in the tree, beside the flat
polygon fill (`src/present/src/polygon.cpp`) and the textured piece raster
(`src/present/model/src/mesh_raster.cpp`). It is not shared with them. The
flat fill draws on a display surface, and the piece raster samples a
texture onto quads. This check has only positions and a colour per piece,
and it shears the picture so a hash can see depth. Sharing would pull a
texture or a display surface into the check, or that shear and the piece
colours into the game picture. The model it is given was read
for its shape alone (`gltf::Detail::shape`), so a replacement cannot yet be
drawn in its own materials, or lit.
