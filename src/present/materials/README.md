# Materials

How a surface is drawn, and which picture or model stands in for an original
one. Presentation only: nothing here writes the simulation, a saved game, or
a random stream. The picture the game presents does not ask this module
anything, so with no enhanced asset installed that picture stays the original.

## Entry points

Namespace `oa::present::materials`, header `include/oa/present/materials.hpp`,
library `oa-present-materials`.

- `Colour` is one sRGB colour. Alpha 255 is opaque.
- `Picture` is a picture in memory: packed red, green, blue, alpha, row by
  row from the top. A picture the lookup stored has
  `width * height * bytes_per_pixel` bytes.
- `Material` is the base colour and four optional maps: normal, roughness,
  emissive and team colour. An empty map name means the surface has no such
  map. The base colour is the colour of a surface that has no texture, and
  the colour a texture is drawn with. This module does not composite them.
  `colour_only` is a base colour and no map. `plain` reports that.
- `Lookup` finds an enhanced texture or model by the original's name. Names
  compare equal when they differ only by ASCII case. A texture and a model
  of the same name do not stand in for each other. `texture` and `model`
  return the enhanced asset when one is installed, and otherwise the
  original the caller passed, as that caller's own bytes.
- `install` copies one enhanced asset. A later install of the same name
  replaces it. A refusal (an empty or over-long name, a picture whose bytes
  do not match its size, an empty or over-large model, or a full catalogue)
  changes nothing. `remove_texture` and `remove_model` drop one name, and
  the next resolve of that name is the original. `clear` drops every asset.
- `material_in_effect` drops map names the lookup has no texture for. The
  base colour stays. With nothing installed, the result names no map.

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
- At most `max_assets` enhanced assets are stored. A picture is at most
  `max_picture_bytes`, and a model at most `max_model_bytes`. A name is at
  most `max_name_bytes`.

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
