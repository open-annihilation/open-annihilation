# Model binding

Binds a high-detail replacement model to the pieces a unit script moves,
so the script still moves, turns, hides and shows them. Presentation only:
nothing here writes the simulation, a saved game, or a random stream. Full
3D draws a unit from `drawn_model` when an installed graphics pack names a
glTF model for its model; a match's `Replacements` finds, reads and binds
that model for any game, and the match keeps the shipped model.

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
  262144 points or 262144 triangles in all, refuses the model. A piece the
  caller names as kept is the shipped piece instead, whole: its points, its
  faces, their textures and its selection face. Its node's mesh, and those
  of the unbound nodes under it, are not used, and a kept name that no piece
  of the shipped model has refuses the model with `the kept piece NAME is
  not a piece of the game's own model`. The
  graphics pack standard says how an author places a model. For a file
  read with its surfaces (`gltf::Detail::surfaces`) that has materials,
  `DrawnModel::faces` gives each triangle's material and its three corners'
  picture coordinates.
- `Replacements` (header `include/oa/present/model_binding/replacements.hpp`)
  holds the replacement models of one match. `find` takes the installed
  packs' lookup, the name the game's archive gives a model, the game's own
  model and the game's render profile. It reads the pack's model once for
  each shipped model, binds it with `drawn_model`, and says in the log
  which pack it came from or why it was refused. The pieces the pack lists
  as kept (`materials::ResolvedModel::kept_pieces`) go to `drawn_model`, so
  every reader of the drawn model draws them as the game's own, and `dress`
  leaves their faces as the game made them. A pack that lists
  `surfaces` for the model has the file checked against them
  (`graphics_pack::model_surface_problem`) and each surface's picture
  copied from the lookup. `dress` is called by the game as it readies a
  model for the shared backends. It marks a model `find` made
  (`scene::MeshModel::from_pack`), with surfaces or without, and gives each
  face of a model with surfaces its own coordinates
  (`scene::MeshFace::corners`) and its material's picture: in the picture's
  own colours (`scene::MeshFace::colours`), or as a team face of ten
  pictures in the game's own indices for a material that takes its owner's
  colour. A picture in its own colours is also written once, for each
  colour set it is asked in, as the game's palette indices
  (`scene::MeshFace::indexed`, `model_pipeline::index_picture`), which the
  processor's raster draws in Software and Hardware 2D. `recolour` writes
  the team pictures and those indices again after the game's palette or
  team colours change, which is why the pictures' own colours are kept
  beside them. Total Annihilation keeps the faces as they were before
  `dress` beside them (`scene::MeshObject::game_faces`): the turned view
  draws those, as it draws a model without surfaces.
- `model_for` chooses bytes. `Query::draw` uses the replacement when it
  is not empty, and the shipped bytes otherwise. `Query::simulation`,
  `Query::hit_test` and `Query::selection` use the shipped bytes, the same
  span the caller passed.

`bind`, `draw`, `drawn_model` and `model_for` do not open files and do not
parse the shipped model: the caller passes the glTF document and the piece
names. `Replacements` reads a pack's files through the lookup it is given.

## A part in its owner's colour

A texel of a part that takes its owner's colour shows a shade of that
colour, and only the texel's brightness chooses the shade: 77 parts of its
red, 150 of its green and 29 of its blue in 256 (`brightness`). The game
gives the indices each team's colour is drawn in, darkest first
(`GameRenderProfile::team_ramp`), and a texel takes the entry at its
brightness times the number of entries, divided by 256. A texel a cut-out
material leaves out takes `ModelPolicy::texture_key`. A team the game gives
no indices for takes, for each texel, the palette index nearest the texel's
own colour that is neither of the policy's keys. The pictures are in the
game's indices, so the game's shade table lights them as it lights its own
team textures.

`ordered_team_ramp` puts a team's shades in that order for every game: each
index once, without the policy's two keys, darkest first by `brightness`.
Each game finds the shades in its own team textures and orders them here.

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
for its shape alone (`gltf::Detail::shape`): the game's picture, not this
check, draws a replacement in its own materials.
