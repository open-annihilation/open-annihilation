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
  does not name is refused. `supportedGames` and `requiredExpansions` are read
  by the shared content-needs reader. `supportedGames` left out means `totala`.
  `requiredExpansions` left out means none. A file
  or shader folder path that contains a colon is refused. `shaders` lists at
  most 16 folders, each an OAShader with its `oashader.yaml`, which
  `oa::present::shader_packs` reads. An `original` must already
  be the stored name the picture asks for. A `suns` entry is the played map's
  stored name and a direction of three whole numbers from 0 to 255, 128 at
  zero. The example pack names no sun. An `effects` list names at most five
  whole-picture effects, `vignette`, `warm`, `cool`, `mono` or `sharpen`,
  each with an optional `strength` from 0 to 1. A key other than `name` or
  `strength` is refused. Full runs the list. Software, Hardware 2D and
  Legacy 3D never do, and the 256 MB graphics floor never reaches Full.
  The example pack names no effect.
- A model asset may hold `surfaces`, each a material's name, one of the pack's
  own pictures and whether the part takes the owner's colour, and
  `kept-pieces`, the pieces the player's own model keeps. A surface's picture
  starts with the pack's id and a slash. It is checked against the pack's
  texture assets once they have all been read.
- `model_surface_problem` (`graphics_pack/model_surfaces.hpp`) compares those
  surfaces with the model's file, read by `src/formats/gltf` with
  `Detail::surfaces`. It returns the first fault, or nothing. The installer
  calls it.
- `model_kept_piece_problem` (the same header) returns the first kept piece
  the model's file has no node for, ignoring ASCII case, or nothing. The
  installer calls it, so `oa-tool pack` and `check` refuse such a pack.
- `describe` writes `oagfx.yaml:<line>:<column>: <key>: <message>`.
- `canonical_archive_name`, `archive_names_equal` and `archive_name_hash` are
  the path rules the pack and the enhanced-asset lookup share. The comparison
  folds ASCII case and turns `\` into `/`. It does not allocate. The extension
  stays, and repeated slashes are not collapsed.
- `PixelFormat`, `Blend`, `MapRole`, `PictureEffect` and `Game` are the words
  a manifest and a material share.

The reader takes the manifest's bytes. It does not open files, and it does
not build a lookup.

## The example

`examples/example-units` is one pack for the base game. `make_example.py`
beside it draws five 64×64 face textures and one glTF binary whose nodes
carry the commander's piece names. `shaders/predator-cloak` and
`shaders/damage-flash` are the two reference OAShaders, Predator Cloak and
Damage Flash, each with its manifest.

## Tests

`formats-graphics-pack` reads the example, a manifest that sets every
optional field, a key the standard does not name, and the path rules
(`textures\Logo.PCX` is the stored path `textures/logo.pcx`; a path without
the extension is a different name). It also covers a model's surfaces and
kept pieces, each refusal with its line and column, a model's file that
does not fit its surfaces, and one with no node for a kept piece.
