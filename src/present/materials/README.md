# Materials

How a surface is drawn, and which picture or model stands in for an original
one. Presentation only: nothing here writes the simulation, a saved game, or
a random stream. With no enhanced asset installed, a resolve returns the
original picture. With the frame's sun off, a lit picture stays that picture.

## Entry points

Namespace `oa::present::materials`, header `include/oa/present/materials.hpp`,
library `oa-present-materials`.

- `Colour` is one sRGB colour. Alpha 255 is opaque.
- `Picture` is a picture in memory. rgba8 is packed red, green, blue, alpha,
  row by row from the top, which is the default. A picture the lookup stored
  has `width * height *` its format's bytes per pixel.
- `Material` is the base colour, optional maps (base, normal, roughness,
  emissive and team colour), a blend, scalar factors, a team-colour range,
  a frame count and a pixel format. An empty map name means the surface has
  no such map. Defaults match a plain colour, so `colour_only` stays plain.
  `plain` is false when any of those is set away from its default.
- `Lookup` finds an enhanced texture or model by the original's name. Names
  compare equal when they differ by ASCII case or by `\` against `/`. The
  extension stays, and a repeated slash is not collapsed. A texture and a
  model of the same name do not stand in for each other. `texture` and
  `model` return the enhanced asset when one matches, and otherwise the
  original the caller passed, as that caller's own bytes.
- Two packs may hold one name. Higher priority wins; equal priority, the
  later install wins. An exact frame or team beats an unframed picture. An
  unframed picture still matches a framed query. `remove_pack` drops that
  pack and the next one shows. `remove_texture` and `remove_model` drop
  every pack's copy of the name.
- `install` of a picture or a model span copies. `install` of a
  `std::vector` takes that buffer and empties it only when the install
  succeeds. A refusal (an empty, over-long or unusable name, a picture whose
  bytes do not match its size, an empty or over-large model, a full
  catalogue, or more than the lookup's byte cap) changes nothing. `clear`
  drops every asset.
- A model may be installed with `surfaces`, its materials and their pictures,
  and `kept_pieces`, the pieces the player's own model keeps. `model` returns
  the lists of the pack whose bytes it returns. Nothing reads them into a
  picture yet.
- `installed_packs` (`materials/installed_pack.hpp`) lists the graphics packs
  a mod carries and the player has installed, in the order they are
  installed: each one's folder, id, name, version, whether it is for the game
  being played, the models it replaces, and why its manifest was refused. It
  opens only manifests. `lookup_from_packs` makes the lookup from that list:
  whole, or with `PackParts::models` only the packs' models and the pictures
  their surfaces name, for a renderer that leaves the battlefield to the
  processor. `Lookup::held_parts` counts what a lookup holds of each part.
  `lookup_from_installed_folders` does both for folders the caller names.
- `install_shaders` keeps one pack's OAShaders, read and checked from the
  folders its `shaders` lists; an empty list drops them. Every pack's list is
  kept, and `installed_shaders` returns them with their pack's priority and
  install order: which one draws a unit is `UnitShading`'s rule
  (`src/present/shader-packs`). A shader folder that cannot be read or
  checked is passed over alone with a `graphics pack PACK: PART: WHY` note;
  the pack's pictures, models and other shaders still install.
- `shader_generation` identifies a lookup's shader set across the run.
  Full 3D keeps its own copy until a new lookup or a change to the installed
  shaders gives it a different generation.
- `make_lookup(false)` returns null and allocates nothing. `make_lookup(true)`
  returns an empty lookup. With nothing installed, resolving a name of any
  length allocates nothing.
- `material_in_effect` drops map names the lookup has no texture for,
  including the base map. The base colour stays, and so does the spelling of
  a map that is kept. With nothing installed, the result names no map.

`Lookup` does not open files. The caller passes each asset's name and
bytes, and those stay valid until `install` returns.

## Lighting

Header `include/oa/present/materials/lighting.hpp`.

- `MapLight` is the sun the frame is drawing with, and the scalar factors a
  stored surface carries. A sun byte is 128 at zero. `enabled` false leaves
  a texel as it was. The frame's sun starts disabled.
- `shade_surface` mixes a team-colour mask, faces the sun with the normal
  (straight up when that picture is absent), keeps a little colour on a
  side-on surface, adds a highlight on a smooth surface, moves metal toward
  white, and adds the emissive picture. A texel of alpha 0 is not lit.
  Alpha is unchanged. With the sun off it returns the texel unchanged.
- `light_rgba` writes that picture. With the sun off it copies the bytes
  and does not light them.
- A lookup stores a surface with `install_surface` and a sun with
  `install_sun`. `surface` and `sun` return them. Names compare as archive
  paths. An empty name, or a name with nothing stored, returns before it
  searches. A sun adds no picture bytes. The extra pictures are copied, and
  they count toward the byte cap, not toward `max_assets`.
- `bind_draw_light` sets the frame's sun. `bind_card_lookup` sets the lookup
  the card bake reads. The picture bind does both from the installed pack
  and the map being played. No stored sun leaves the sun off.
- `lit_card_pixels` is the picture a Full 3D card packs. The frame's sun off
  returns the caller's bytes when the stored surface does not change the
  colour and the file is rgba8. A base map, a base colour other than white,
  a tiling other than one, or a team range on a palette picture writes the
  caller's buffer even with the sun off. A palette picture's bytes are
  indices into the game palette. Blend, the material format, frames and
  map role are stored and do not change a texel. The sun on resizes that
  buffer and returns the lit bytes. The extra pictures and the factors come
  from the bound lookup. The team colour is the caller's. The caller keeps
  that buffer alive while the span is in use.
- `install_declared` stores those parameters with the surface. The base map
  counts toward the byte cap. `install_surface` stores the four extra
  pictures and the three factors, and leaves the other parameters at the
  defaults that do not change a texel.
- A pack may name up to five whole-picture effects: vignette, warm, cool,
  mono and sharpen, each with a strength from 0 to 1. The winning pack's
  list replaces any other list. A later install of that pack that names no
  list drops the one stored before. Effects add no picture bytes. Full
  applies the bound list to the whole battlefield. Software and Hardware 2D
  never run it, and the 256 MB graphics floor never reaches
  Full, so it is not forced on there. `apply_picture_effects` is that pass.
  Sharpen keeps one copy of the picture and resizes it only when the size
  changes.
- One drawing thread. The texel shade allocates nothing and writes nothing
  in the simulation. Software and Hardware 2D do not read a sun.

## State

A lookup owns the bytes it copied. An enhanced result points into that
storage until the asset is replaced or removed, or the lookup is cleared
or destroyed. An original result points at the caller's bytes. One lookup
is for one thread. It has no lock.

## Invariants

- With no enhanced asset of a name installed, resolve returns the caller's
  original bytes, unchanged.
- Removing the installed asset makes the next resolve return the original
  picture.
- Installing copies. Changing the caller's buffer afterwards does not change
  the stored asset, and does not change the original the caller still holds.
- A texture name is never resolved as a model, or the other way round.
- The base colour of a material is kept when a map name is dropped.
- At most `max_assets` enhanced names are stored. Extra frames of a name
  already stored do not take another name. A picture is at most
  `max_picture_bytes`, a model at most `max_model_bytes`, and the lookup
  stores at most `max_installed_bytes` of them together. `lookup_from_packs`
  takes a lower cap from its caller; a file with no room left (`Lookup::room`)
  is refused before it is read. A name is at most
  `max_name_bytes`.

## Tests

`present-materials` covers a colour with no map, an empty lookup, a set
that replaces one texture and one model, removal and `clear` returning the
original picture, case, a name that is not the same asset, refusals, a full
catalogue, and a map the lookup cannot supply. `present-materials-lighting`
covers a sun off, a side sun, and each extra picture.
`present-materials-declared` covers each other material parameter and each
whole-picture effect, as stored bytes.
`app-live-unit-shading` checks that Full 3D reuses unchanged shaders and
refreshes them after replacement, removal, clearing or construction of
another lookup in the same storage.
`present-gpu-world-face-textures` covers the list and the lookup made from it:
no pack, one, one for the other game, a broken one, and two that replace one
model.

## Known limitations

A live card face whose frame sun is on is shaded from the pictures bound
for its texture. A stored declaration that changes the colour is applied
with the sun off as well. With neither, that face stays the unlit picture.
The lookup does not read a package, and it does not fold letters outside
ASCII.
