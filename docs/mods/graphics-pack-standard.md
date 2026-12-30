# The graphics pack standard

A graphics pack replaces pictures and models the game draws. It does not
change the simulation, a saved game, or what network play compares. The
manifest is `oagfx.yaml`. The package kind is `oagfx`, the file extension is
`.oagfx`, and an installed pack lives in the Graphics folder. A mod can
also carry packs in sub-folders of its own
([A pack inside a mod](#a-pack-inside-a-mod)). For a step-by-step
walkthrough from an original unit to a checked pack, see
[Writing a graphics pack](graphics-pack-guide.md).

The file is the same strict YAML a mod profile uses, but longer: UTF-8, at
most 8 MiB and 524288 values (scalars, mappings and lists), one document, no anchors, aliases, tags, merge keys or block scalars. A `#`
starts a comment.

The reader refuses a key this standard does not name. There is no `game` key.

## Top level

| Key | Required | What it holds |
| --- | --- | --- |
| `oagfx` | yes | `1` |
| `id` | yes | lower-case kebab-case, 1 to 64 bytes |
| `name` | yes | 1 to 64 bytes, no control character |
| `version` | yes | a mutator version in quotes, such as `"1.0"` |
| `author` | yes | a mapping; `name` is required and `email` is optional |
| `description` | no | 1 to 2000 bytes; a line feed is allowed |
| `priority` | no | a whole number from -1000 to 1000; the default is 0 |
| `supportedGames` | no | a list of base-game ids; leaving it out means `[totala]` |
| `requiredExpansions` | no | a list of expansion ids; leaving it out, or an empty list, means none |
| `licence` | yes | 1 to 2000 bytes, the licence the author fills in; a line feed is allowed |
| `requires` | no | a mapping whose only key is `engine` |
| `homepage` | no | an `http://` or `https://` address |
| `tags` | no | one to four lower-case kebab-case tags |
| `assets` | no | a list of at most 32768 assets |
| `materials` | no | a list of at most 4096 materials |
| `suns` | no | a list of at most 4096 suns |
| `effects` | no | a list of at most 5 whole-picture effects |
| `shaders` | no | a list of at most 16 folders, each holding one [shader](#shaders) |

`supportedGames` names `totala`, `totala-demo`, `kingdoms` and
`kingdoms-demo`, in the order written. An empty list is refused. At most 16
ids, none repeated. Leaving the key out means the pack is for `totala`. The
install refuses a pack that does not list the game it is being installed
for, with the same sentence the other package kinds use. A demo and the full
game of one title count as the same title.

`requiredExpansions` names built-in expansions, in the order written. An
empty list means none. At most 16 ids, none repeated. An expansion must
extend a game the list names by that game's own id. `iron-plague` extends
`kingdoms`, so the list must hold `kingdoms`. `kingdoms-demo` is the same
title when the install asks which game is in play, and it is not the id
`kingdoms`. `supportedGames: [kingdoms-demo]` with
`requiredExpansions: [iron-plague]` is refused. `supportedGames: [kingdoms,
kingdoms-demo]` with `requiredExpansions: [iron-plague]` is accepted.
`iron-plague` is not a base game: writing it in `supportedGames` is
refused. The same reader, and the same refusal text, is what a mod, a map
pack and a language pack use for these two keys.

`licence` is text the author writes. It names the terms the pack is offered
under. A line feed is allowed. Any other control character is refused.

`requires.engine` is an engine requirement, the same grammar a mod uses.
`homepage` and `tags` follow the shared package-key rules. An empty tag list
is refused: leave the key out.

`priority` decides which pack supplies a name they both hold. A higher
priority wins. Equal priorities, the pack installed later wins. Removing the
winner restores the other. Removing a name drops every pack's copy of that
name. A lookup holds the packs of one game. The game is not part of the name.

## What a pack may not carry

A pack holds only its author's own work, or work the author may distribute.
It must not hold either game's files. A picture made by editing, upscaling
or tracing a shipped texture is made from game data and is not accepted. A
model made from a shipped model is made from game data and is not accepted.
A model may name a piece of the player's own model to keep
([Kept pieces](#kept-pieces)), and holds no copy of it.

## How to name what a pack replaces

Every `original`, and every map name, is already in stored form:

- ASCII letters are lower case.
- Separators are `/`. A `\` is not stored form.
- No leading `/`.
- No empty segment, and no `.` or `..` segment. A repeated `/` is an empty
  segment, so it is refused rather than collapsed.
- No NUL byte.
- At most 256 bytes.

A draw finds a stored name by folding ASCII case and turning `\` into `/`.
That comparison does not drop a leading slash and does not collapse a
repeated slash, so `/armpanel3` and `armpanel3` are different names, and
`maps//plain.tnt` and `maps/plain.tnt` are different names.

The string is not the same kind of name for every thing a pack can replace.
It is the string the picture asks the lookup for.

### A unit's face texture

The string is the texture's sequence name, as the model library keys it,
with no extension and no directory. The engine asks the lookup for that
sequence name: `face_picture` passes `MeshTexture::name`, which is the
sequence name, case-folded.

Total Annihilation, the commander's panel: `armpanel3`

Kingdoms, an Aramon archer, from the base game's archives: `tuniclogo4`

### A model

The string is the model file's archive path in stored form, and the
extension is part of the name. The lookup is asked for that string. The
bytes are then read with the glTF binary reader and bound by piece name.
`objects3d/armcom` is not `objects3d/armcom.3do`. Every renderer that claims
replacement models (Software, Hardware 2D and Full 3D) draws every unit of
that model from the pack's model; see [Model bytes](#model-bytes) and
[What each renderer draws from a pack](#what-each-renderer-draws-from-a-pack).

A pack may name a model the player's installation does not have. The name is
never asked for, so the asset does nothing and refuses nothing. A pack for
Kingdoms can therefore hold Iron Plague's units beside the base game's
without `requiredExpansions`, which would shut out players without the
expansion.

Total Annihilation, the commander: `objects3d/armcom.3do`

Kingdoms, that archer, from the base game's archives: `objects3d/araarch.3do`

### A feature or a sprite

The string is the sequence name, case-folded, with no extension. When a
picture is drawing replacements, `sprite_picture` asks the lookup for that
name and for the frame the original animation is showing. The animation's
durations decide which frame that is.

Kingdoms' Full 3D draws the picture in place of the frame, stretched over
the frame's own width and height with the hotspot where it was. A frame
the game puts together from layers keeps its own picture. Total
Annihilation draws no replacement sprite yet.

A tool that draws into a canvas of its own calls `draw_sprite_frame`, whose
rules follow. The picture may be any size. A whole scale is canvas pixels per original
pixel, from 1 to 4, the range truecolour terrain uses for texels per map
pixel. A scale of 0 or more than 4 draws nothing. The sprite's box on the
canvas is the palette frame's width and height times the scale. The place
is the hotspot in canvas pixels, and the box's top-left is that place minus
the origin times the scale, so the hotspot stays on the same point of the
picture at every scale. Canvas pixel `x` of the box reads texel
`x * (source width - 1) / (frame width * scale - 1)`, truncating, and the
same down. A one-pixel edge reads texel 0, and the last pixel reads the
last texel. A picture exactly the frame's size times the scale is drawn
texel for pixel, and at scale 1 nothing changes. The useful sizes are the
frame's size times 1, 2, 3 or 4. The palette fall-back draws each palette
pixel as a scale by scale block. Alpha 0 leaves the canvas pixel unwritten.
Otherwise `den = source alpha * 255 + canvas alpha * (255 - source alpha)`,
the result alpha is `den / 255`, and each colour is
`(source * source alpha * 255 + canvas * canvas alpha * (255 - source alpha)) / den`,
every division truncating.

A `team` on a feature or sprite picture is never matched, because the query
asks for no team. A frame past 255 cannot be named, so it takes the unframed
picture or the palette frame. The canvas that would be drawn is at most
4096 pixels on an edge and at most 4194304 pixels; past either limit it is
left unwritten. The picture itself is a lookup picture: one picture is at
most 256 MiB, and the lookup at most [what the computer
allows](#what-a-lookup-keeps), and a picture past that is not installed.

A feature, an explosion and any other sprite animation use this name.

Total Annihilation, a tree: `tree1`

Kingdoms, an Aramon tree, from the base game's archives: `aratree01`

### A map's terrain

The string is the map file's archive path in stored form, extension
included. When a picture is drawing replacements, `map_terrain_picture`
asks the lookup for that name.

Total Annihilation: `maps/coast to coast.tnt`

Kingdoms, from the base game's archives: `maps/inner circle.tnt`

A pack that is of no use without Iron Plague says so:

```yaml
supportedGames: [kingdoms]
requiredExpansions: [iron-plague]
```

Those names are in the expansion's archives, not the base game's. The
academy's pad: `creonpad`. The academy: `objects3d/creacad.3do`. A cave
bone: `cavbones01`. A map: `maps/alkhest quadrille.tnt`.

### Covering picture

A pack supplies one covering picture for a map. Pictures per tile are not
part of this format.

A covering picture's edges are the map's tiles, times 32, times the scale.
The scale is 1, 2, 3 or 4 texels per map pixel, the same on both edges. The
picture is packed red, green, blue, alpha, four bytes a texel. It has to
fit in 192 MiB.

When the declared scale does not fit, the store keeps the highest scale
from 1 to that declared scale which divides it and whose picture fits. It
keeps the top-left texel of each block of (declared divided by kept) texels
on a side. A scale that fits but does not divide the declared scale is not
used. When no scale fits, the covering picture is not kept. The map keeps
its classic terrain.

Seven Islands is 640 tiles on a side. One covering picture of it does not
fit at any scale from 1 to 4, so that map keeps its classic terrain. A 60
by 60 map declared at 4 texels per map pixel does not fit at 4; 3 would fit
the byte budget but does not divide 4, so the store keeps scale 2.

## A file path

A `file` path, or a folder `shaders` lists, is a package path: `/`
separates parts, no part is empty, `.` or `..`, no leading slash and no
`\`, and the path is at most 256 bytes. A colon is refused. `C:/x` is not a
package path, and it is refused before any install joins the path onto a
folder. File paths are unique under the same folding as a stored name, and
each shader folder is unique against them and against the other folders.

## Picture bytes

A texture file is raw. It has no header. Rows run from top to bottom, and
pixels in a row run from left to right. The bytes are tightly packed: a row
has no padding at the end.

| Format | Bytes of one pixel | Order |
| --- | --- | --- |
| `rgba8` | 4 | red, green, blue, alpha, one byte each |
| `r8` | 1 | one byte |
| `rg8` | 2 | two bytes |
| `rgba16` | 8 | red, green, blue, alpha, two bytes a channel |
| `palette8` | 1 | one index |

`width * height *` that size is at most 256 MiB. An edge is from 1 to 16384.

A colour map (`map-role` `colour`, which is the default for `base`,
`emissive` and `team-colour`) is a colour, read as sRGB. A data map
(`map-role` `data`, which is the default for `normal` and `roughness`) is
numbers, read as data, not as a colour.

`palette8` is one byte, an index from 0 to 255 into the game palette.

`rgba16` is eight bytes a pixel in the channel order above. No picture in
this build reads an `rgba16` file, and this standard does not add a byte
order inside a channel. A colour an author must reproduce exactly should be
`rgba8`.

## Model bytes

A model file is a glTF 2.0 binary (`.glb`). The engine's reader is
`load_binary` in `src/formats/gltf`. Pieces bind by name, ignoring ASCII
case, in `src/present/model-binding`. A node carries the piece's name. Extra
nodes are allowed. A piece with no node is refused, and so is a piece name
longer than 256 bytes.

The reader takes the whole file. The length word must equal the file's size.
Positions are signed 16.16 fixed point: 65536 is one file unit. It copies
triangle lists only (`mode` 4, or omitted) and a `POSITION` accessor of
`FLOAT` `VEC3`. It refuses a field past the file, a count over its limit, a
second JSON or binary chunk, a buffer named by a URI, a sparse accessor, a
required extension, a node that is its own ancestor, a position that is not
finite or does not fit in 16.16, a skin, morph targets, a node with two
parents, a scene root that is also a child, and a scene that lists a node
twice. `asset.version` is exactly `2.0`. At most one buffer, and it has no
URI. A view shared by two accessors must set `byteStride`. A matrix's last
row is `0, 0, 0, 1`.

Materials and texture coordinates are read only for a model that lists
[surfaces](#surfaces). In any other model they are ignored, whatever they
hold. Normals, tangents and vertex colours (`COLOR_0`) are never read.
Animations, cameras, textures and images are ignored, and an image URI is
never followed: a model's pictures are the pack's own texture assets.

### Surfaces

`surfaces` on a model asset gives each of the model's materials one of the
pack's own pictures. Full 3D draws the model with them, from above and with
its camera turned, as [A model's own pictures](#a-models-own-pictures) says.
Software and Hardware 2D draw the model with them too, in the colours of the
game's palette ([In Software and Hardware 2D](#in-software-and-hardware-2d)).

```yaml
id: stone-lodes
assets:
  - original: objects3d/aralode.3do
    file: objects3d/aralode.glb
    role: model
    surfaces:
      - material: Stone
        texture: stone-lodes/stone
      - material: Banner
        texture: stone-lodes/banner
        owner-colour: true
    kept-pieces: [spinner]
  - original: stone-lodes/stone
    file: textures/stone.rgba
    role: texture
    width: 64
    height: 64
  - original: stone-lodes/banner
    file: textures/banner.rgba
    role: texture
    width: 16
    height: 16
```

| Key | Required | What it holds |
| --- | --- | --- |
| `material` | yes | the name of a material in the `.glb`, exactly as written there, case included; 1 to 256 bytes with no control character, and no two surfaces the same |
| `texture` | yes | the `original` of a texture asset of this pack, in stored form |
| `owner-colour` | no | `true` or `false`; the default is `false`; `true` when the part takes the colour of the unit's owner |

A model lists 1 to 256 surfaces; leave the key out for none. The `texture`
starts with the pack's `id` and a `/`, so that it is not the name of a
shipped texture, and names a texture asset of the same pack whose `format`
is `rgba8` and which has no `frame` and no `team`. The manifest is refused
otherwise, with the line and column of the name. A texture is looked up as
every other one is, so another pack that lists the same `original` can win
it by [priority](#top-level).

A model with `surfaces` must fit them. The installer and `oa-tool pack` and
`check` refuse the package, naming the `.glb` and the material, when:

- the `.glb` has no material of a name `surfaces` lists;
- a triangle list has no material, a material with no name, or one
  `surfaces` does not list, whether or not the scene shows its mesh;
- a triangle list has no `TEXCOORD_0`;
- the `.glb` holds more than 256 materials, a material's name is longer than
  256 bytes, or a primitive names a material that is not there;
- a material's `alphaMode` is `BLEND`. It may be `OPAQUE`, the default, or
  `MASK`, which marks the picture's clear texels as cut out;
- `TEXCOORD_0` is not a `VEC2` of `FLOAT`, or of `UNSIGNED_BYTE` or
  `UNSIGNED_SHORT` with `normalized` set, does not hold one pair for each
  position, or holds a number that is not finite or does not fit in 16.16.

A picture whose file the package does not hold is refused as any other
missing file is.

A coordinate of 0, 0 is the picture's top left and 1, 1 its bottom right. A
coordinate outside 0 to 1 is held at the picture's edge: a picture does not
repeat. The `.glb`'s samplers, `alphaCutoff`, `doubleSided` and texture
transforms are not read.

### A model's own pictures

Each triangle of a model with `surfaces` shows the picture of its material,
laid by the triangle's own three coordinates:

- A coordinate is multiplied by the picture's width or height, and the
  place is held from half a texel inside one edge to half a texel inside
  the other, so a corner at 0 or 1 shows the edge's own texels and nothing
  from beside the picture.
- A picture is drawn in its own colours, through the display's gamma. A
  building's faces are lit as its shipped faces are; a mobile unit's are not.
- A material whose `alphaMode` is `MASK` leaves out each texel whose alpha
  is below 128. Any other material draws every texel, whatever its alpha.
- A part with `owner-colour` shows shades of the colour of the unit's owner,
  and only a texel's brightness chooses the shade. The brightness is 77
  parts of its red, 150 of its green and 29 of its blue in 256, rounded
  down. The owner's shades are the colours the game draws that owner's team
  textures in, from the darkest to the brightest, and a texel takes the
  shade at its brightness times the number of shades, divided by 256 and
  rounded down. So black takes the darkest shade and white the brightest.
- Seen from above, the pack's `materials`, its maps and its sun do not act
  on a model's own pictures.
- With the camera turned, a picture is found by its name as every installed
  picture is, so the sun and the maps declared for that name light it, and
  the model is shaded as its shipped model is in that view. The coordinates,
  the cut-out rule and the owner's shades are the same as from above.

A picture that `surfaces` name is at most 2044 pixels on an edge, which is
less than a texture asset may have. A model whose file does not fit its
`surfaces`, or one of whose pictures is larger than that or cannot be read as
colours, is not drawn: the game says so in its log and draws that unit type
from its shipped model.

### Kept pieces

`kept-pieces` on a model asset lists the pieces that stay as the player's own
model has them, whole. It holds 1 to 256 piece names of 1 to 256 bytes with
no control character, none repeated ignoring ASCII case; leave the key out
for none. A name matches a piece's, and a node's, ignoring ASCII case.

A kept piece is drawn from the player's own model: its points, its faces,
their textures and running pictures, and its owner's colour where its faces
take it. It keeps its place and turns about the same point, and the unit's
script moves, turns, hides and shows it as before. The pack holds no copy of
the piece. `surfaces` say nothing of it: its faces are the shipped ones.

The `.glb` still needs a node for a kept piece, as for every piece. The
node's own mesh is not drawn, and neither are the meshes of the nodes under
it that are bound to no piece, so the node may hold a stand-in for a
viewer, or nothing. A piece bound under a kept piece is drawn as its own
node says.

The installer and `oa-tool pack` and `check` refuse the package, naming the
`.glb` and the piece, when a kept piece is not the name of a node of the
`.glb`. A kept piece that the player's own model has not got refuses that
model alone: the game says so in its log, in one line that names the piece,
and draws that unit type from its shipped model.

An Open Annihilation older than `surfaces` and `kept-pieces` refuses a
manifest that writes either, as it refuses every key it does not know. A
pack that uses them sets `requires.engine` to the release it was made with.

### How a model is drawn

Software, Hardware 2D and Full 3D draw a unit of a unit type whose model
the pack names from the pack's model, in Total Annihilation and in Kingdoms.
The match still moves
and hits the shipped model, so a pack changes no simulation result, and a
saved game or a network game is the same with it or without. The pointer
finds a unit by the triangles drawn, so on Full 3D it finds the pack's model;
in Software and Hardware 2D selection, hits and the pointer keep the shipped
model. Each piece of the shipped model takes its node's mesh:

- The piece keeps the shipped piece's place: its parent and its offset from
  that parent. The node's own translation is not used, and its rest scale
  and rotation (or its matrix's) turn its mesh about the piece's origin. The
  unit's script moves, turns, hides and shows the piece as before.
- One file unit is one map pixel (65536 in 16.16), and the file's x, y and z
  are the piece's own, as the shipped model stores them.
- A node bound to no piece is drawn with the piece of its nearest bound
  ancestor. A node with no bound ancestor is not drawn.
- Without `surfaces`, each triangle is drawn as the shipped piece's most
  common face: with that face's texture, or in its colour. A piece with no
  face of its own takes the model's most common face. So the shipped
  textures, and the pack's pictures for them, colour the model. With
  `surfaces`, each triangle shows its material's picture
  ([A model's own pictures](#a-models-own-pictures)).
- A piece that `kept-pieces` lists takes nothing from its node: it is the
  shipped piece, whole ([Kept pieces](#kept-pieces)).
- A piece holds at most 65536 points, and the whole model at most 262144
  points and 262144 triangles, however many nodes name the same mesh. A
  kept piece's points and faces are not counted.

The game writes one line to its log for each model: the pack, the model's
name and how many points it is drawn with, or why it was refused. A model
that cannot be read or bound leaves that unit type drawn from its shipped
model; everything else the pack holds still draws.

### In Software and Hardware 2D

In Software and Hardware 2D the processor draws the battlefield, and it
draws a replaced unit from the pack's model: the same pieces, bound the same
way, with the pack's pictures and the owner's colour. These renderers read a
pack's models and the pictures their `surfaces` name, and no other part of
it.

- The game's frame there holds palette colours. Each texel of a surface's
  picture takes the palette colour nearest its own: the smallest sum of the
  differences of red, green and blue, the first entry of the palette where
  two are as near. A texel a `MASK` material leaves out stays clear.
- A part with `owner-colour` is drawn in the shades of its owner's colour,
  chosen by each texel's brightness, as
  [A model's own pictures](#a-models-own-pictures) says.
- The model is lit as the game lights its own models in these renderers: a
  Total Annihilation building through the game's shade table when Shading
  is on, a mobile unit unlit; a Kingdoms unit through its side's shade
  table when shading is on.
- A Kingdoms side has a palette of its own, so one picture can show slightly
  different colours on two sides' units.
- A unit being built shows the game's build effect over the pack's model,
  and its shadow, its tint under water, its cloak and its fading at death
  are the game's own, made from the pack's shape.
- A Kingdoms unit turned to stone or frozen shows the game's stone or ice
  over the pack's model in place of the pack's pictures.
- A model without `surfaces` is drawn in the shipped piece's most common
  face, as everywhere else.
- Zoom scales the finished picture, as it does for the game's own models.

Both games draw these the same way. A model that stands still is kept as
drawn, so it costs no more each frame than the game's own.

### What each renderer draws from a pack

| Part of a pack | Software | Hardware 2D | Full 3D |
| --- | --- | --- | --- |
| Models, with the pictures their `surfaces` name and the owner's colour | yes | yes | yes |
| Pictures for the game's own textures, ground and sprites | no | no | yes |
| Materials | no | no | yes |
| A map's sun | no | no | yes |
| Whole-picture effects | no | no | yes |
| Shaders | no | no | yes |

Software and Hardware 2D open only a pack's manifest, its models and the
pictures those models' `surfaces` name; the pack's other files are not read
and take no memory there. With no pack that gives a model, they read
nothing after the manifests and draw exactly what they drew before.

### A model too large for the card

Full 3D draws most models on the graphics card, which holds at most 16384
textures, 65536 points and 65536 triangle corners (three a triangle, six a
four-cornered face) for one model. A larger model is drawn on the processor
instead, with every face still taking the pack's picture, and the log says
once which model and which limit.

The limits are 256 bytes for a name, 4096 nodes, 4096 meshes, 8192
primitives, accessors and buffer views, 256 children of one node, 65536
vertices of one primitive, 262144 vertices in the file, 786432 indices,
1048576 elements in one accessor, a JSON chunk of 4 MiB and 262144 JSON
values. A JSON number is rounded to the nearest step, ties to even.

## Shaders

A shader changes how Full 3D colours a unit, fragment by fragment, on the
graphics card. It is an OAShader: a folder holding a manifest,
`oashader.yaml`, and one GLSL source file beside it. A pack lists its
shader folders under `shaders`, in the order it prefers them. The folder is
the whole shader: the same folder, unchanged, is what a mod carries in a
sub-folder of its own, and what a standalone `.oashader` package holds.
The engine finds a shader by its folder and its manifest, whoever holds the
folder.

### The manifest

`oashader.yaml` is the same strict YAML as `oagfx.yaml`, at most 64 KiB and
256 values. A key this table does not name is refused.

| Key | Required | What it holds |
| --- | --- | --- |
| `oashader` | yes | `1` |
| `id` | yes | lower-case kebab-case, 1 to 64 bytes |
| `name` | yes | 1 to 64 bytes on one line |
| `version` | yes | a version in quotes, such as `"1.0"` |
| `author` | yes | a mapping; `name` is required and `email` is optional |
| `licence` | yes | 1 to 2000 bytes; a line feed is allowed |
| `description` | no | 1 to 2000 bytes; a line feed is allowed |
| `stage` | yes | `unit`, the only stage this standard defines |
| `draws` | no | which units it draws: `all`, `cloaked`, `damaged` or `unfinished`; the default is `all` |
| `source` | yes | the source's file name beside the manifest: lower case, `a`-`z`, `0`-`9`, `-`, `_` and `.`, ending in `.glsl`, at most 64 bytes |
| `inputs` | no | the [inputs](#inputs) the source reads, each named once; leave the key out for none |

`draws` picks the units: `cloaked` a unit drawn cloaked, `damaged` a unit
hit within the last eight seconds (while `oa_damage` is above 0),
`unfinished` a unit still being built, and `all` every unit.

### The unit stage

The source is GLSL 4.50, core profile, as Vulkan takes it. It is the body of
a fragment stage: the engine writes the version line, every input and
output, and `main`. The source defines one function, which is its entry
point:

```glsl
vec4 oa_unit_colour(vec4 standard);
```

It runs once for each fragment of a unit the shader draws. `standard` is the
colour the game's own look gives that fragment, lit, tinted under water and
faded by fog as the scene draws it, with straight alpha: the picture's
coverage times the unit's opacity, which is 0.5 for a cloaked unit. The
function returns the fragment's colour, red, green, blue and alpha from 0
to 1, straight alpha, blended over the picture as the scene blends: the
colour times alpha, plus the picture times one minus alpha. A fragment the
standard look leaves clear is never handed to the function. `discard` draws
nothing at that fragment.

The source may also declare its own functions, constants and `#define`s.
Each of these is refused, with the file and line named:

- a byte that is not printable ASCII, tab, line feed or carriage return,
  in a comment too;
- a directive other than `#define`, `#undef`, `#if`, `#ifdef`, `#ifndef`,
  `#elif`, `#else` and `#endif`;
- the qualifiers `layout`, `uniform`, `buffer`, `shared`, `attribute` and
  `varying`, and `in`, `out` or `inout` outside a function's parameters;
- a `gl_` name other than `gl_FragCoord` and `gl_FrontFacing`;
- a name beginning `oa_` or `OA_` that this section does not define, and an
  input that `inputs` does not list;
- more than 32 tags in `OA_TAG`;
- a source with no `oa_unit_colour`, a source larger than 256 KiB, and an
  empty one.

The source is then compiled twice. First against the names below alone, so
that a name this standard does not define is refused at the source's own
line. Then inside the game's own unit stage, where a name that the game's
stage already uses, such as a function of its own, is refused at the line
that declares it.

### Inputs

Each input is a name the source reads. It is read from the unit as the
picture draws it, and nothing a shader does is written back.

| Input (`inputs`) | Name | Type | What it holds |
| --- | --- | --- | --- |
| `health` | `oa_health` | `float` | health over the unit type's maximum, 0 to 1 |
| `build` | `oa_build` | `float` | build progress, 0 to 1; 1 once finished |
| `cloaked` | `oa_cloaked` | `bool` | the unit is drawn cloaked |
| `veterancy` | `oa_veterancy` | `uint` | the veterancy level under the match's veterancy rule; with 3.1c's, a level per 5 kills |
| `team-colour` | `oa_team_colour` | `vec3` | the owner's colour, red, green and blue, 0 to 1, as the radar draws the owner |
| `side` | `oa_side` | `uint` | the number of the unit type's side (`OA_SIDE`) |
| `unit-name` | `oa_unit_name` | `uint` | the number of the unit type's name, as its unit file names it (`OA_NAME`) |
| `tags` | `oa_tags` | `uint` | bit n is set when the unit type holds the source's tag n (`OA_TAG`) |
| `damage` | `oa_damage` | `float` | 1 at a hit, falling to 0 over eight seconds of match time |
| `time` | `oa_time` | `float` | seconds of match time; still while the game is paused |
| `world` | `oa_world` | `vec3` | the fragment's place in the world, in map pixels: x east, height, z |
| `screen` | `oa_screen`, `oa_texel` | `vec2` | the fragment's place in the picture, 0 to 1 from the top left, and one picture pixel in those units |
| `scene` | `oa_scene` | `sampler2D` | the picture as drawn before the units shaders draw, read at `oa_screen` for what lies behind the unit |

A string cannot reach GLSL, so a side, a unit name and a tag reach it as
numbers. `OA_NAME(name)` and `OA_SIDE(name)` are written in the source as
the number of that name: 32-bit FNV-1a over its bytes, with ASCII letters
folded to lower case, which `oa_unit_name` and `oa_side` hold for the unit.
`OA_NAME(armcom)` matches the Arm commander, `OA_SIDE(core)` a Core unit.
`OA_TAG(name)` is written as the bit of that tag. The tags are the
categories a unit type's file lists (`KBOT`, `SHIP`, `LEVEL1` and the
rest), matched without regard to case; the first tag the source names is
bit 0, the next new one bit 1, up to 32. A name in a macro is letters,
digits, `_` and `-`, 1 to 64 bytes.

```glsl
bool commander_kbot() {
    return oa_unit_name == OA_NAME(armcom) || (oa_tags & OA_TAG(kbot)) != 0u;
}
```

A shader is handed only units the picture draws, as the player sees them:
a unit the fog or the player's sight hides is not drawn and not shaded, and
an enemy's cloaked unit that the player cannot see is not drawn at all.

### How a unit is drawn with a shader

A unit a shader draws leaves the graphics card's model path and is drawn
from the frame's vertices, held back with the translucent units. After the
rest of the scene, the picture so far is copied to `oa_scene`, and then each
shaded unit is drawn over it, its depth tested against the scene. A unit no
ready shader draws is drawn exactly as with no pack installed.

### Several shaders

One shader draws a unit. It is the first, in the order below, that has
compiled and whose `draws` takes the unit:

1. the player's standalone shader packages, in the alphabetical order of
   their ids;
2. the pack with the higher `priority` first;
3. equal priorities, the pack installed later first;
4. within one pack, the shader listed first under `shaders` first.

The others are not run on that unit. A shader that does not take a unit
leaves it to the next: with Predator Cloak (`draws: cloaked`) above Damage
Flash (`draws: damaged`), a cloaked unit shimmers and a damaged visible unit
flashes.

Why one: a shader replaces a unit's colour, and two in a row would each need
to know what the other leaves, which the standard cannot promise. One winner
is the rule pictures, models, suns and effects already follow between packs,
so an author can tell which shader a player sees, and a unit costs one
extra draw at most.

### Where shaders run

Full 3D compiles each shader on the machine that runs it, the first time it
draws, for the graphics interface it draws with: SPIR-V for Vulkan, and
Metal shading language 2.1 for Metal. Software and Hardware 2D
never run a shader and draw as they do without one, and a machine that never
reaches Full 3D never compiles one. Total Annihilation runs a pack's shaders
while the camera is turned. Kingdoms runs them from every camera: while a
shader draws a unit in its view from straight above, the renderer of the
turned view draws that view, each thing in the same place. A build made without the shader compiler refuses every
shader with one line in the log.

A shader that cannot be read or checked when the pack is read, or that does
not compile, is passed over alone with a line in the game's log, `graphics
pack PACK: PART: WHY`, where PART is the shader's folder or id and WHY names
the file and line. Its units keep the game's own look, including the
standard cloak, and every other shader, picture and model of the pack still
draws.

A shader changes no simulation result, saved game, or what network play
compares: it reads what the picture draws and writes only the picture.

### The reference shaders

The example pack carries the first two OAShaders, for authors to start
from:

- `shaders/predator-cloak`, Predator Cloak (`draws: cloaked`): a cloaked
  unit is drawn as a shimmer that bends the picture behind it, so that it is
  nearly invisible, in place of the standard cloak.
- `shaders/damage-flash`, Damage Flash (`draws: damaged`): a unit throbs a
  little brighter, toward warm white, as it takes damage, and is back to its
  own look within about two seconds.

## Assets

Each asset is a mapping.

| Key | Required | What it holds |
| --- | --- | --- |
| `original` | yes | the stored name from [How to name what a pack replaces](#how-to-name-what-a-pack-replaces) |
| `file` | yes | the package path of the bytes in this pack |
| `role` | yes | `texture` or `model` |
| `format` | texture | `rgba8`, `r8`, `rg8`, `rgba16` or `palette8`; the default is `rgba8` |
| `width` | texture | a whole number of pixels, from 1 to 16384 |
| `height` | texture | a whole number of pixels, from 1 to 16384 |
| `frame` | no | a whole number from 0 to 255; absent matches any frame |
| `team` | no | a whole number from 0 to 9; absent matches any team |
| `surfaces` | no | a model's materials and their pictures ([Surfaces](#surfaces)) |
| `kept-pieces` | no | the pieces the player's own model keeps ([Kept pieces](#kept-pieces)) |

A model carries none of `format`, `width`, `height`, `frame` or `team`, and a
texture neither `surfaces` nor `kept-pieces`.

`original`, `role`, `frame` and `team` together are unique. Two frames of one
picture are two assets. A texture and a model may share an `original`.

## Materials

Each material is a mapping. One material per `original`. A map name is a
stored name, under the same rules as an `original`. It need not be a file in
the pack. An empty string is refused: leave the key out.

Full 3D's card bake reads some of these keys into the face it packs.
`base`, `base-colour` and `tiling` change that face with the sun off.
`team-range` does too, for a `palette8` texture that has no base map, and
the unit's team is part of that place. `normal`, `roughness`, `emissive`,
`team-colour`, `roughness-factor`, `metallic`, `emissive-strength` and
`two-sided` are read when the map being played has a sun in
[Suns](#suns). `blend`, the material `format`, `frames` and `map-role` are
recorded, and no picture in this build reads them into a texel. With no sun
and every colour-changing key at its default, a face stays the texture
asset. Software and Hardware 2D do not read a material.

| Key | Required | What the bake does |
| --- | --- | --- |
| `original` | yes | the stored name the material restates |
| `base` | no | when the map is rgba8, it is the face's colour picture, including with the sun off |
| `normal` | no | with the sun on, a byte is a direction, 128 at zero; an absent map faces straight up |
| `roughness` | no | with the sun on, a byte is roughness |
| `emissive` | no | with the sun on, the picture is added after the shade |
| `team-colour` | no | with the sun on, the mask mixes the unit's team colour |
| `base-colour` | no | four whole numbers from 0 to 255, red, green, blue, alpha; the default is 255, 255, 255, 255; each channel, including alpha, is multiplied by that byte over 255, with the sun off as well |
| `roughness-factor` | no | a number from 0 to 1; the default is 1; with the sun on it scales roughness |
| `metallic` | no | a number from 0 to 1; the default is 0; with the sun on it mixes the lit colour toward white |
| `emissive-strength` | no | a number from 0 to 16; the default is 0; with the sun on it scales the emissive add |
| `tiling` | no | a number greater than 0 and at most 64; the default is 1, which repeats a map once; the bake wraps with it, with the sun off as well |
| `blend` | no | `opaque`, `cutout`, `alpha` or `additive`; the default is `opaque`; recorded, not used by any picture |
| `two-sided` | no | `true` or `false`; the default is `false`; with the sun on a back face is lit; with the sun off the face is unchanged |
| `format` | no | a pixel format; the default is `rgba8`; recorded, not used by any picture. The texture file's own `format` is how that file's bytes are read |
| `frames` | no | a whole number from 1 to 256; the default is 1; recorded, not used by any picture |
| `team-range` | no | for a `palette8` texture with no base map, an index in the range is the unit's team colour and any other index is the game palette, four bytes an entry, with no gamma; an rgba8 texture does not read it |
| `map-role` | no | a mapping of map names to `colour` or `data`; recorded, not used by any picture. A map is read as its bytes |

`team-range.first` is a whole number from 0 to 255. `team-range.count` is a
whole number from 1 to 256. `first + count` is at most 256. Absent means the
material names no team range.

`map-role` may name `base`, `normal`, `roughness`, `emissive` and
`team-colour`. The defaults are colour, data, data, colour and colour.

## Suns

Each sun is a mapping. One sun per `map`. The map name is a stored name,
under the same rules as an `original`. Full 3D's card bake lights a face
when the map being played has a sun here. Software and Hardware 2D do not
read it. With no sun for that map, the face is not lit. A base
map, a base colour, a tiling or a palette team range can still change it.

| Key | Required | What it holds |
| --- | --- | --- |
| `map` | yes | the played map's stored name, `maps/NAME.tnt`; `NAME` alone is read too, and comes first where both are given |
| `direction` | yes | three whole numbers from 0 to 255; 128 is zero |

A byte of 255 is the positive end and 0 the negative end. The example pack
names no sun, so a face it replaces stays the picture.

## Effects

`effects` is a list of at most five mappings. Each name appears once. An
empty list is refused: leave the key out. Full applies the list to the
whole battlefield on every frame, in the usual view and in the turned and
tilted view, in the order written, after heat distortion when that is in
view. With no effect bound, the turned view is not read back for this list.
A photo's colour grade already reads that frame back, and the list uses
that read. Software and Hardware 2D never
run effects. A machine at the 256 MB graphics floor never reaches Full, so
the effects are not forced on there. The names are fixed.

| Key | Required | What it holds |
| --- | --- | --- |
| `name` | yes | `vignette`, `warm`, `cool`, `mono` or `sharpen` |
| `strength` | no | a number from 0 to 1; the default is 1; 0 leaves the picture unchanged |

A name outside that list is refused, and so is a key other than `name` and
`strength`. A higher priority replaces the whole list. Equal priority, the
later pack wins. Effects add no picture bytes. The example pack names none.

## When a pack cannot be read

A pack whose manifest cannot be read is not drawn, and the others are. In a
pack that is read, an asset, material, sun or shader that cannot be read or
stored (a missing file, a picture whose bytes are not the size it names, a
full lookup) is passed over alone: the game draws its own picture or model
for that name, and every other name keeps the pack's. Each one passed over
adds a line to the game's log, `graphics pack PACK: PART: WHY`, which names
the pack by its id, or by its folder when the manifest cannot be read.

## What a lookup keeps

A lookup stores at most 256 MiB of one picture or model. Installed in total
it stores at most an eighth of the computer's memory, and never more than
512 MiB: 32 MiB of 256 MiB, 512 MiB from 4 GiB. A file with no room left is
not read, the log names it, and the game draws its own art. A surface's extra pictures, including its base map, are
stored with that texture and count toward the byte cap. A sun is stored by
the map's name and adds no picture bytes. A pack's effect list is stored
whole and adds none either. An exact frame or team beats an unframed picture, even
when the unframed picture comes from a pack with a higher priority. Among
matches of the same kind, priority and then install order decide.

A picture that claims programmable materials is what reads an installed pack
into a lookup. With that claim off, resolving a name allocates nothing.

## A pack inside a mod

A mod profile's `bundledPackages` names sub-folders of the mod's folder by
package path, the same kind of path as a pack's `file` paths and the
folders its `shaders` lists
([the OAMOD standard](oamod-standard.md#48-packages-a-mod-carries)). Each
sub-folder is a pack under this standard: its own `oagfx.yaml`, its files
and its shader folders, read from that sub-folder. Every rule above holds
for it, including what a pack may not carry.

The game reads a mod's packs only while that mod plays, with the packs of
the player's Graphics folder. The mod's packs are read first, in the order
the profile names them, and the Graphics folder's after them. So a higher
priority wins a name; at equal priority a pack in the Graphics folder wins
over the mod's, and a pack the mod names later wins over one it names
earlier. A pack's shaders are read from their folders as an installed
pack's are, and the rule for [several shaders](#several-shaders) chooses
among them.

A sub-folder with no readable `oagfx.yaml` is passed over with the line in
[When a pack cannot be read](#when-a-pack-cannot-be-read), naming the
sub-folder, and the mod's other packs still draw.

## Network play

A graphics pack is not part of presence, the simulation hash, or the unit
table. A pack a mod carries is not part of the mod's sim hash or full hash. A catalogue entry of kind `oagfx` carries neither `sim_hash` nor `hacks`.

## The example

This tree ships one pack at
`src/formats/graphics-pack/examples/example-units`. `make_example.py` beside
it draws seven 64×64 pictures and one glTF binary. Five pictures replace
`armpanel3`, `corve01b`, `armpanel2`, `armpanel1` and `graynoise3`. The model
replaces `objects3d/armcom.3do`, and its nodes carry the commander's piece
names. Its torso carries two squares, one of each of its two materials: the
body's shows `example-units/armcom-body`, four blocks of one colour each,
and the owner's shows `example-units/armcom-owner`, a dark and a light
block, in the colour of the unit's owner. Its two shader folders are the [reference shaders](#the-reference-shaders). The bytes are original work
under the same licence as the engine. The script does not read a game's files.
