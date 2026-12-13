# The graphics pack standard

A graphics pack replaces pictures and models the game draws. It does not
change the simulation, a saved game, or what network play compares. The
manifest is `oagfx.yaml`. The package kind is `oagfx`, the file extension is
`.oagfx`, and an installed pack lives in the Graphics folder.

The file is the same strict YAML a mod profile uses: UTF-8, at most 256 KiB,
one document, no anchors, aliases, tags, merge keys or block scalars. A `#`
starts a comment.

The reader refuses a key this standard does not name.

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
| `game` | yes | `totala`, `totala-demo`, `kingdoms` or `kingdoms-demo` |
| `requires` | no | a mapping whose only key is `engine` |
| `homepage` | no | an `http://` or `https://` address |
| `tags` | no | one to four lower-case kebab-case tags |
| `assets` | no | a list of at most 4096 assets |
| `materials` | no | a list of at most 4096 materials |
| `shader` | no | one package path ending in `.glsl` |

`requires.engine` is an engine requirement, the same grammar a mod uses.
`homepage` and `tags` follow the shared package-key rules. An empty tag list
is refused: leave the key out.

`priority` decides which pack supplies a name they both hold. A higher
priority wins. Equal priorities, the pack installed later wins. Removing the
winner restores the other. Removing a name drops every pack's copy of that
name. A lookup holds the packs of one game; `game` is not part of the name.

## Archive paths

An `original`, and every map name, is an archive path in stored form:

- ASCII letters are lower case.
- Separators are `/`. A `\` is not stored form.
- No leading `/`.
- No empty segment, and no `.` or `..` segment. A repeated `/` is an empty
  segment, so it is refused rather than collapsed.
- No NUL byte.
- At most 256 bytes.
- The extension is part of the name. `textures/logo` is not `textures/logo.pcx`.

A draw finds a stored path by folding ASCII case and turning `\` into `/`.
`textures\Logo.PCX` finds `textures/logo.pcx`. That comparison does not drop a
leading slash and does not collapse a repeated slash, so `/textures/logo.pcx`
and `textures//logo.pcx` are different names from `textures/logo.pcx`.

A `file` or `shader` path is a package path: `/` separates parts, no part is
empty, `.` or `..`, no leading slash and no `\`, and the path is at most 256
bytes. `shader` ends in `.glsl`. File paths are unique under the same folding
as an archive path, and the shader path is unique against them.

## Assets

Each asset is a mapping.

| Key | Required | What it holds |
| --- | --- | --- |
| `original` | yes | the archive path of the picture or model the game already has |
| `file` | yes | the package path of the bytes in this pack |
| `role` | yes | `texture` or `model` |
| `format` | texture | `rgba8`, `r8`, `rg8`, `rgba16` or `palette8`; the default is `rgba8` |
| `width` | texture | a whole number of pixels, from 1 to 16384 |
| `height` | texture | a whole number of pixels, from 1 to 16384 |
| `frame` | no | a whole number from 0 to 255; absent matches any frame |
| `team` | no | a whole number from 0 to 9; absent matches any team |

A pixel of `rgba8` is 4 bytes, `r8` is 1, `rg8` is 2, `rgba16` is 8 and
`palette8` is 1. `width * height *` that size is at most 256 MiB.

A model carries none of `format`, `width`, `height`, `frame` or `team`.

`original`, `role`, `frame` and `team` together are unique. Two frames of one
picture are two assets. A texture and a model may share an `original`.

## Materials

Each material is a mapping. One material per `original`. A map name is an
archive path in stored form. It need not be a file in the pack. An empty
string is refused: leave the key out.

| Key | Required | What it holds |
| --- | --- | --- |
| `original` | yes | the archive path the material restates |
| `base` | no | the base map |
| `normal` | no | the normal map |
| `roughness` | no | the roughness map |
| `emissive` | no | the emissive map |
| `team-colour` | no | the team-colour map |
| `base-colour` | no | four whole numbers from 0 to 255, red, green, blue, alpha; the default is 255, 255, 255, 255 |
| `roughness-factor` | no | a number from 0 to 1; the default is 1 |
| `metallic` | no | a number from 0 to 1; the default is 0 |
| `emissive-strength` | no | a number from 0 to 16; the default is 0 |
| `tiling` | no | a number greater than 0 and at most 64; the default is 1 |
| `blend` | no | `opaque`, `cutout`, `alpha` or `additive`; the default is `opaque` |
| `two-sided` | no | `true` or `false`; the default is `false` |
| `format` | no | a pixel format; the default is `rgba8` |
| `frames` | no | a whole number from 1 to 256; the default is 1 |
| `team-range` | no | a mapping of `first` and `count` |
| `map-role` | no | a mapping of map names to `colour` or `data` |

`team-range.first` is a whole number from 0 to 255. `team-range.count` is a
whole number from 1 to 256. `first + count` is at most 256. Absent means the
material names no team range.

`map-role` may name `base`, `normal`, `roughness`, `emissive` and
`team-colour`. The defaults are colour, data, data, colour and colour.

## What a lookup keeps

A lookup stores at most 256 MiB of one picture or model, and at most 512 MiB
installed in total. An exact frame or team beats an unframed picture, even
when the unframed picture comes from a pack with a higher priority. Among
matches of the same kind, priority and then install order decide.

## Network play

A graphics pack is not part of presence, the simulation hash, or the unit
table. A catalogue entry of kind `oagfx` carries neither `sim_hash` nor `hacks`.

## The example

This tree ships one pack at
`src/formats/graphics-pack/examples/example-units`: five 2×2 unit pictures,
one model and one surface shader, under the same licence as the engine. The
pictures and the model are original bytes. The shader is stored text.
