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
