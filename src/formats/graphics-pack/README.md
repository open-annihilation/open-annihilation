# Graphics pack

A graphics pack replaces pictures and models the game draws. The manifest is
`oagfx.yaml`. Reading it does not draw, and it does not change the simulation
or what network play compares.

The format is [the graphics pack standard](../../../docs/mods/graphics-pack-standard.md).

## Entry points

Namespace `oa::formats::graphics_pack`, header `include/oa/formats/graphics_pack.hpp`,
library `oa-formats-graphics-pack`.

- `read_manifest` reads `oagfx.yaml`. It collects every broken rule and leaves
  the caller's manifest unchanged when any rule is broken. A key the standard
  does not name is refused. An archive path must already be the stored form.
- `describe` writes `oagfx.yaml:<line>:<column>: <key>: <message>`.
- `canonical_archive_name`, `archive_names_equal` and `archive_name_hash` are
  the path rules the pack and the enhanced-asset lookup share. The comparison
  folds ASCII case and turns `\` into `/`. It does not allocate. The extension
  stays, and repeated slashes are not collapsed.
- `PixelFormat`, `Blend`, `MapRole` and `Game` are the words a manifest and a
  material share.

The reader takes the manifest's bytes. It does not open files, and it does
not build a lookup.

## The example

`examples/example-units` is one pack: five 2×2 unit pictures, one model and
one surface shader, for the base game. The pictures and the model are
original bytes. The shader is stored; this build does not compile it.

## Tests

`formats-graphics-pack` reads the example, a manifest that sets every
optional field, a key the standard does not name, and the path rules
(`textures\Logo.PCX` is the stored path `textures/logo.pcx`; a path without
the extension is a different name).
