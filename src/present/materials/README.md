# Materials

How a surface is drawn, and which picture or model stands in for an original
one. Presentation only: nothing here writes the simulation, a saved game, or
a random stream. The picture the game presents does not ask this module
anything, so with no enhanced asset installed that picture stays the original.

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
- `make_lookup(false)` returns null and allocates nothing. `make_lookup(true)`
  returns an empty lookup. With nothing installed, resolving a name of any
  length allocates nothing.
- `material_in_effect` drops map names the lookup has no texture for,
  including the base map. The base colour stays, and so does the spelling of
  a map that is kept. With nothing installed, the result names no map.

The lookup does not open files. The caller passes each asset's name and
bytes, and those stay valid until `install` returns.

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
  stores at most `max_installed_bytes` of them together. A name is at most
  `max_name_bytes`.

## Tests

`present-materials` covers a colour with no map, an empty lookup, a set
that replaces one texture and one model, removal and `clear` returning the
original picture, case, a name that is not the same asset, refusals, a full
catalogue, and a map the lookup cannot supply.

## Known limitations

The picture the game presents does not consult the lookup, so an installed
asset does not change a frame. A caller that does ask, and finds nothing
installed, is given the original picture. The lookup does not read a
package, and it does not fold letters outside ASCII.
