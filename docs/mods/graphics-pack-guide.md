# Writing a graphics pack

A graphics pack changes how the game looks. It leaves the simulation,
saved games and network play alone. Models and their own pictures are
for every renderer: Software, Hardware 2D and Full 3D draw a pack's models
with the pictures their `surfaces` name and their owner's colour. Full 3D
also draws replacement textures, terrain, effects and shaders, and a
pack's map `suns`. Kingdoms draws the same parts, except that its Full
3D draws no whole-picture effects yet. For installation and the
switches in Settings, see
[Playing with graphics packs](../graphics-packs/playing-with-graphics-packs.md).

This guide walks through replacing one unit from start to finish: finding
the original unit's model, piece names and face textures, drawing an
original truecolour texture, adding surface maps and a map sun, building a
high-detail glTF model bound to the unit's pieces, packing and checking
the finished `.oagfx` file, and writing a unit shader. The complete format
rules are [the graphics pack standard](graphics-pack-standard.md). A
second working pack ships in this tree at
`src/formats/graphics-pack/examples/example-units`.

**Original work only.** A pack must hold only your own work, or work you
may distribute. Never ship files extracted from a game, pictures made by
editing, upscaling or tracing a shipped texture, or models derived from a
shipped model
([What a pack may not carry](graphics-pack-standard.md#what-a-pack-may-not-carry)).
Extracting an original file during authoring is only for reading its piece
names, offsets and texture names.

## Contents

- [1. Inspecting an original unit](#1-inspecting-an-original-unit)
- [2. Laying out the pack folder](#2-laying-out-the-pack-folder)
- [3. Drawing replacement textures](#3-drawing-replacement-textures)
- [4. Adding surface maps, a material and a sun](#4-adding-surface-maps-a-material-and-a-sun)
- [5. Building a high-detail replacement model](#5-building-a-high-detail-replacement-model)
- [6. Worked example: Ridge Commander](#6-worked-example-ridge-commander)
- [7. Packing and checking the pack](#7-packing-and-checking-the-pack)
- [8. Installing and testing in Full 3D](#8-installing-and-testing-in-full-3d)
- [9. Writing a unit shader](#9-writing-a-unit-shader)
- [10. Whole-picture effects and bundling in a mod](#10-whole-picture-effects-and-bundling-in-a-mod)
- [11. Targeting Total Annihilation: Kingdoms](#11-targeting-total-annihilation-kingdoms)
- [12. Troubleshooting and publishing](#12-troubleshooting-and-publishing)

## 1. Inspecting an original unit

Before drawing anything, find the exact names the renderer asks the
graphics-pack lookup for. Every `original` name and every `map` name in
`oagfx.yaml` must already be in **stored form**:

- ASCII letters are lower case.
- Path separators are `/`, never `\`.
- No leading `/`, no empty segment (`//`), and no `.` or `..` segment.
- At most 256 bytes, with no NUL byte.

The string differs by what you are replacing:

| What you replace | Stored name form | Example |
| --- | --- | --- |
| A unit's face texture | sequence name, no directory and no extension | `glow` |
| A unit's model | archive path, extension included | `objects3d/armcom.3do` |
| A map (for `suns` or covering terrain) | archive path, extension included | `maps/coast to coast.tnt` |
| A feature or sprite | sequence name, no directory and no extension | `tree1` |

### Finding the model and its piece and texture names

Use `oa-tool list` and `oa-tool extract` against your own installation's
archives to inspect a unit without modifying the installation:

```sh
# Find the unit definition and model archive paths.
oa-tool list "/path/to/Total Annihilation/totala1.hpi" | grep -i armcom

# Copy the unit definition and model into a temporary scratch folder
# outside your pack folder.
oa-tool extract "/path/to/Total Annihilation/totala1.hpi" units/armcom.fbi /tmp/armcom.fbi
oa-tool extract "/path/to/Total Annihilation/totala1.hpi" objects3d/armcom.3do /tmp/armcom.3do
```

In `armcom.fbi`, `Objectname=ARMCOM;` gives the model archive path
`objects3d/armcom.3do`.

A `.3do` file stores 52-byte object headers (one per piece, linked by
sibling and child offsets, with 16.16 fixed-point offsets from each piece's
parent) and 32-byte primitive headers that name each textured face's
sequence or palette colour. When you pair a replacement texture with a
high-detail replacement model, each triangle of a bound piece takes that
piece's **most common visible face** (or the model's most common face when
the piece has no visible faces of its own). This short Python script prints
every piece name, its offset from its parent in map pixels, its most common
visible face, and every texture sequence name the model uses:

```python
#!/usr/bin/env python3
"""Print piece names, offsets, common faces and texture names from a .3do file."""

import struct
import sys
from pathlib import Path


def cstr(data: bytes, offset: int) -> str:
    if offset <= 0 or offset >= len(data):
        return ""
    end = data.index(0, offset)
    return data[offset:end].decode("ascii", errors="replace")


def inspect(path: Path) -> None:
    data = path.read_bytes()
    textures = set()
    model_best = (0, None)
    stack = [(0, 0)]
    seen = set()
    print("Pieces:")
    while stack:
        offset, depth = stack.pop()
        if offset in seen:
            continue
        seen.add(offset)
        fields = struct.unpack_from("<13i", data, offset)
        prim_count = fields[2]
        x, y, z = (fields[4] / 65536.0, fields[5] / 65536.0, fields[6] / 65536.0)
        name = cstr(data, fields[7])
        prim_offset = fields[10]
        sibling = fields[11]
        child = fields[12]
        counts: dict[tuple[str, int], int] = {}
        best = None
        best_count = 0
        piece_textures: list[str] = []
        for i in range(prim_count):
            prim = struct.unpack_from("<8i", data, prim_offset + i * 32)
            colour_index, corner_count, tex_offset, is_coloured = (
                prim[0], prim[1], prim[4], prim[7]
            )
            tex = cstr(data, tex_offset)
            if corner_count < 3 or (not tex and is_coloured == 0):
                continue
            folded = tex.lower()
            if folded:
                textures.add(folded)
                if folded not in piece_textures:
                    piece_textures.append(folded)
            key = (tex, 0 if tex else colour_index)
            counts[key] = counts.get(key, 0) + 1
            if counts[key] > best_count:
                best = key
                best_count = counts[key]
        if best is not None and best_count > model_best[0]:
            model_best = (best_count, best)
        if best is None:
            common_note = "  common=none"
        elif best[0]:
            common_note = f"  common={best[0].lower()} ({best_count})"
        else:
            common_note = f"  common=colour:{best[1]} ({best_count})"
        indent = "  " * depth
        tex_note = f"  textures: {', '.join(piece_textures)}" if piece_textures else ""
        print(f"{indent}{name}  offset=({x:.2f}, {y:.2f}, {z:.2f}){common_note}{tex_note}")
        if sibling:
            stack.append((sibling, depth))
        if child:
            stack.append((child, depth + 1))
    if model_best[1] is not None:
        winner = model_best[1][0].lower() if model_best[1][0] else f"colour:{model_best[1][1]}"
        print(f"\nModel most common face: {winner} ({model_best[0]})")
    print("\nUnique face texture sequences:")
    for tex in sorted(textures):
        print(f"  {tex}")


if __name__ == "__main__":
    inspect(Path(sys.argv[1]))
```

For `objects3d/armcom.3do`, the fifteen pieces are:

`ground`, `pelvis`, `lthigh`, `lleg`, `rthigh`, `rleg`, `torso`, `ruparm`,
`biggun`, `rbigflash`, `luparm`, `nanolath`, `lfirept`, `nanospray`, `head`.

If you replace only textures (keeping the shipped model), any non-team face
texture such as `armpanel3`, `graynoise3`, `corve02a`, `camob4`, `metal3c`,
`noise6c`, `camob6` or `glow` shows on the faces that name it. If you also
replace the model, check the `common=...` column so you replace a texture
that actually wins a piece:

- `glow` wins `torso` (10 faces) and is the model's overall most common
  face, so replacing `glow` colours `torso`, any detail child attached to
  `torso`, and `nanospray` (which has no visible faces of its own). Because
  `glow` is an 8-frame animated sequence on the shipped model, omitting
  `frame` in `assets` replaces every frame of it.
- `camob6` wins `pelvis` (2 faces), `camob3` wins `lthigh` and `rthigh`
  (2 faces each), `corsea6b` wins `lleg` and `rleg` (2 faces each),
  `camob5` wins `ruparm` (1 face), and `noise6c` wins `nanolath` (2 faces).
- By contrast, `armpanel3` appears only once (on `nanolath`, behind
  `noise6c`), so replacing `armpanel3` alone shows on the shipped model but
  not on a replacement model.

On a shipped model, per-team logo sequences (such as `32xlogos` on
`biggun`) stay on the palette path; a replacement face texture supplies
team colour through the material's `team-colour` mask (when the map has a
sun) or through a `palette8` texture with `team-range`.

## 2. Laying out the pack folder

A graphics pack is one folder holding `oagfx.yaml` at its top, packed into
a `.oagfx` zip archive. Keep your generator scripts, source `.png` artwork
and 3D project files **outside** the pack folder:

```text
build-ridge-commander.py        # kept outside the pack folder
ridge-commander/                # the folder passed to oa-tool pack
  oagfx.yaml
  textures/
    glow.rgba
    glow-normal.rgba
    glow-rough.rgba
    glow-emissive.rgba
    glow-team.rgba
  objects3d/
    armcom.glb
```

If the pack also includes unit shaders ([Section 9](#9-writing-a-unit-shader)),
each shader lives in its own sub-folder listed under `shaders` (for example
`shaders/damage-flash/` holding `oashader.yaml` and `damage-flash.glsl`).

**Strict layout rule.** Both `oa-tool pack` and the game's installer refuse
any file inside the pack folder that `oagfx.yaml` does not declare. The
only files a pack may hold are:

1. `oagfx.yaml` at the top;
2. each file named by an entry in `assets[].file`;
3. `oashader.yaml` and `.glsl` files directly inside each folder listed
   under `shaders`.

A stray `README.md`, `.png`, `.blend` or Python script inside the folder is
refused as outside the layout. Also run `oa-tool pack` from **outside** the
pack folder so the written `.oagfx` archive does not land inside it.

Two manifest rules catch authors early:

- `id` is lower-case kebab-case (1 to 64 bytes). It must not begin with
  `own-` (reserved for the player's own folders) and must not be a Windows
  device name.
- `version` is always quoted (`"1.0"`), because an unquoted `1.0` is a YAML
  number.

## 3. Drawing replacement textures

A texture file in a graphics pack is raw, tightly packed pixel bytes with
no header and no padding at the end of a row. Rows run from top to bottom,
and pixels in a row run from left to right.

| Format | Bytes per pixel | Channel order | Notes |
| --- | --- | --- | --- |
| `rgba8` | 4 | red, green, blue, alpha | Standard choice; drawn by Full 3D as face textures and read as material surface maps |
| `palette8` | 1 | palette index (0–255) | Drawn by Full 3D using the game palette; supports `team-range` |
| `r8` | 1 | one byte | Accepted by manifest and installer; not drawn or read as a surface map by this build |
| `rg8` | 2 | two bytes | Accepted by manifest and installer; not drawn or read as a surface map by this build |
| `rgba16` | 8 | red, green, blue, alpha (2 bytes each) | Accepted by manifest and installer; not drawn or read as a surface map by this build |

Every texture asset must satisfy:

- `width` and `height` are whole numbers from 1 to 16384.
- The file's exact byte length is `width * height * bytes_per_pixel`. Even
  one extra or missing byte causes `oa-tool pack`, `oa-tool check` and the
  runtime loader to refuse it.
- One picture is at most 256 MiB, and all installed packs together store at
  most an eighth of the computer's memory, up to 512 MiB (including extra
  surface maps): 128 MiB on a computer with 1 GiB. The game draws its own
  art for a file past that.

Each replacement texture is declared under `assets`:

```yaml
assets:
  - original: glow
    file: textures/glow.rgba
    role: texture
    format: rgba8
    width: 64
    height: 64
```

Optional `frame` (0 to 255) and `team` (0 to 9) keys target a single
animation frame or team; omitting them matches any frame or team. An exact
`frame` or `team` match wins over an unframed asset even if the unframed
asset comes from a higher-priority pack.

### Converting a painted PNG to raw `.rgba`

Paint your artwork in any image editor as an sRGB PNG with an alpha
channel, then write raw `rgba8` bytes outside the pack folder:

```python
from PIL import Image
img = Image.open("source/glow.png").convert("RGBA")
open("ridge-commander/textures/glow.rgba", "wb").write(img.tobytes())
print(img.size)  # copy width and height into oagfx.yaml
```

The worked example in [Section 6](#6-worked-example-ridge-commander) writes
every texture with Python's standard library alone so it needs no third-party
packages.

## 4. Adding surface maps, a material and a sun

A `materials` entry attaches surface maps and material parameters to one
`original` texture name. Full 3D's card bake reads a material in two tiers:

1. **Always active in Full 3D (sun off or on):**
   - `base`: stored name of an installed `rgba8` texture used as the face's
     colour picture.
   - `base-colour`: four bytes `[r, g, b, a]` (0–255, default
     `[255, 255, 255, 255]`) multiplied into each channel.
   - `tiling`: number greater than 0 and at most 64 (default `1`), wrapping
     the texture across the face.
   - `team-range`: `first` (0–255) and `count` (1–256, `first + count <= 256`)
     for a `palette8` texture with no `base` map, replacing indices in that
     range with the unit's team colour.

2. **Active in Full 3D when the played map has a `suns` entry:**
   - `normal`, `roughness`, `emissive`, `team-colour` surface maps;
   - `roughness-factor` (0 to 1, default `1`), `metallic` (0 to 1, default
     `0`), `emissive-strength` (0 to 16, default `0`) and `two-sided`
     (`true` or `false`, default `false`).

`blend`, material `format`, `frames` and `map-role` are validated and
recorded by the manifest reader, and are not yet applied by Full 3D's bake.

### Declaring surface maps as `rgba8` assets

Every map named by a material (`base`, `normal`, `roughness`, `emissive`,
`team-colour`) is resolved from the lookup by its stored name, and **must
be declared in `assets` with `format: rgba8`**. A map name that is not an
installed `rgba8` texture is treated as absent. Surface maps may have any
dimensions; when a surface map's size differs from the base texture, Full
3D samples it across the face by proportional coordinates (or wraps it when
`tiling` is not 1).

| Surface map | Channels read | Meaning of byte values |
| --- | --- | --- |
| `normal` | R = X, G = Y, B = Z | Signed direction centred at `128` (`value - 128`). Straight up is `[128, 255, 128, 255]`, which is also the default when omitted. |
| `roughness` | R | `0` = smooth (strongest highlight), `255` = matte. Multiplied by `roughness-factor`. |
| `emissive` | R, G, B | Colour added after lighting, scaled by `emissive-strength`. Because `emissive-strength` defaults to `0`, you must set it above `0` for an emissive map to show. |
| `team-colour` | R | Mask mixing the base colour toward the owner's team colour (`0` = base colour, `255` = full team colour) before lighting. |

In lighting, a face pointing away from the sun keeps a floor of `40 / 255`
brightness (`two-sided: true` lights both sides by taking the magnitude of
the dot product). `metallic` blends the lit colour toward white before
shading. A texel with alpha `0` is left unlit.

### Adding a sun for a map

Lighting and surface maps turn on whenever the played map matches an entry
under `suns`:

```yaml
suns:
  - map: "maps/coast to coast.tnt"
    direction: [192, 224, 160]
```

Each component of `direction` is a whole number from `0` to `255` with
`128` at zero (`255` positive, `0` negative): `[128, 255, 128]` is straight
overhead, `[255, 128, 128]` is a low side sun, and `[192, 224, 160]` is a
high angled sun.

A pack may hold suns and nothing else. It then needs no `assets`, and every
unit, building and feature keeps the game's own picture.

Real-time sun shadows from a pack's `suns` entry are on by default in
Full 3D on machines above the low-memory floor, and are
controlled by `open-annihilation.sun-shadows` (`1` or `0`) in the
preferences file ([Settings](../settings.md)). They are drawn while the
camera is turned.

## 5. Building a high-detail replacement model

A replacement model is a **glTF 2.0 binary** (`.glb`), declared under
`assets` with `role: model` and none of the texture keys (`format`,
`width`, `height`, `frame`, `team`):

```yaml
  - original: objects3d/armcom.3do
    file: objects3d/armcom.glb
    role: model
```

### How pieces bind to the shipped model

When Software, Hardware 2D or Full 3D first draws a unit type whose model a
pack replaces, the engine binds the `.glb` nodes to the shipped `.3do`
pieces, the same way in each:

- **Every shipped piece must have a matching node.** Node names match piece
  names ignoring ASCII case, taking the first unused node of that name. If
  any piece is missing, the model is refused with
  `the replacement is missing pieces: ...` and the unit draws with its
  shipped model.
- **Extra detail nodes are supported.** Any unbound child node is folded
  into the piece of its nearest bound ancestor, keeping its local offset
  relative to that ancestor. An unbound scene root has no bound ancestor
  and is not drawn.
- **Pivots come from the shipped model.** Each bound piece keeps the
  shipped piece's parent link and offset from that parent. The bound node's
  own `translation` is ignored; its rest `rotation` and `scale` (or the
  linear part of its `matrix`) orient its mesh around the piece's origin.
  Unit scripts move, turn, hide and show pieces exactly as before.
- **Units and axes.** One glTF file unit equals one map pixel (`65536` in
  16.16 fixed point), on the shipped model's stored axes (Y up).
- **Simulation stays untouched.** Movement, weapon firepoints, hit bounds,
  saved games, network hashes and shattered debris keep the shipped model.
  In Full 3D, pointer picking uses the drawn triangles of the replacement;
  in Software and Hardware 2D it keeps the shipped model.
- **Face colouring.** Each triangle of a bound piece takes the shipped
  piece's most common visible face (its texture or solid colour), or the
  model's most common face when the shipped piece has no visible faces of
  its own (for example `nanospray` on `objects3d/armcom.3do`). Replacing
  those winning face textures in the same pack colours the high-detail
  model.

### Export checklist for `.glb` files

The game's glTF binary reader is strict and rejects features it does not
support. When exporting from Blender or another 3D editor, verify every
item below:

- **glTF 2.0 binary (`.glb`)** with `asset.version` equal to `"2.0"`, one
  JSON chunk and at most one embedded `BIN` chunk (no external buffer URI).
- **No required extensions.** Turn off Draco mesh compression and any
  vendor extension that adds `extensionsRequired`.
- **Triangle lists only** (`mode` 4 or omitted) with `POSITION` as `FLOAT`
  `VEC3`. Indices (when present) must be `UNSIGNED_BYTE`, `UNSIGNED_SHORT`
  or `UNSIGNED_INT` scalars.
- **No skins, no morph targets, no sparse accessors.** Bake any armature
  into separate per-piece nodes before exporting.
- **Clean scene graph.** Every node has at most one parent, no node is its
  own ancestor, a scene lists no node twice, and **a node listed as a
  child of another node must not also be listed as a scene root**.
- **Shared buffer views.** If two accessors share one `bufferView`, that
  view must set `byteStride`. Giving each accessor its own `bufferView`
  avoids the issue altogether.
- **Positions fit signed 16.16 fixed point** (`-32768` to `+32767.99998`,
  finite numbers only).
- **Ignored fields.** Normals, tangents, vertex colours, animations,
  cameras, textures and images in the `.glb` are ignored (an image URI is
  never followed). UVs and materials are read only for a model that lists
  [surfaces](graphics-pack-standard.md#surfaces), which Full 3D draws with
  the pack's pictures, and Software and Hardware 2D draw in the game's
  palette colours.

### Giving a model its own pictures and team colours

Give each triangle list a named material and a pair of texture coordinates
(`TEXCOORD_0`) at each vertex. Save the picture separately as an `rgba8`
texture asset of at most 2044 pixels on an edge: a model with a larger one
is refused, and the shipped model is drawn. Give its `original` a name
beginning with your pack's `id` and a slash, such as `ridge-commander/banner`.

In the model's `surfaces`, match each `material` to its exact name in
the `.glb` and set `texture` to the picture's `original`. For a banner
in the owner's team colour, give the cloth its own material and set
`owner-colour: true` on that surface. Paint the folds dark and the
highlights light. The game uses the picture's brightness to pick a shade
of the owner's colour. Leave the flag off the pole to keep its own paint.

### Geometry budgets

| Limit | Maximum | What happens past it |
| --- | --- | --- |
| Vertices in one piece | 65,536 | Model refused; shipped model drawn |
| Vertices in the whole model | 262,144 | Model refused; shipped model drawn |
| Triangles in the whole model | 262,144 | Model refused; shipped model drawn |
| Nodes / meshes / primitives | 4,096 / 4,096 / 8,192 | File refused; shipped model drawn |
| Card points / triangle corners | 65,536 / 65,536 | Model still draws on the processor instead of the card, with one log line |

## 6. Worked example: Ridge Commander

This worked example replaces Total Annihilation's Arm Commander
(`objects3d/armcom.3do`), its `glow` torso texture (which wins `torso` with
10 faces and is the model's overall most common face, so it colours
`torso`, its detail child `torso_crest`, and `nanospray`) with all four
surface maps (`normal`, `roughness`, `emissive`, `team-colour`), and adds a
sun for Coast to Coast (`maps/coast to coast.tnt`). The model builds all
fifteen commander pieces as original faceted boxes plus one extra unbound
detail child node (`torso_crest`) attached to `torso`.

### The manifest (`ridge-commander/oagfx.yaml`)

```yaml
oagfx: 1
id: ridge-commander
name: Ridge Commander
version: "1.0"
author:
  name: Ridge Workshop
description: Original commander torso texture, surface maps and high-detail model.
priority: 10
licence: GPL-3.0-only. Original work of Ridge Workshop.
tags: [units]
assets:
  - original: glow
    file: textures/glow.rgba
    role: texture
    format: rgba8
    width: 64
    height: 64
  - original: glow-normal
    file: textures/glow-normal.rgba
    role: texture
    format: rgba8
    width: 64
    height: 64
  - original: glow-rough
    file: textures/glow-rough.rgba
    role: texture
    format: rgba8
    width: 64
    height: 64
  - original: glow-emissive
    file: textures/glow-emissive.rgba
    role: texture
    format: rgba8
    width: 64
    height: 64
  - original: glow-team
    file: textures/glow-team.rgba
    role: texture
    format: rgba8
    width: 64
    height: 64
  - original: objects3d/armcom.3do
    file: objects3d/armcom.glb
    role: model
materials:
  - original: glow
    base: glow
    normal: glow-normal
    roughness: glow-rough
    emissive: glow-emissive
    team-colour: glow-team
    base-colour: [255, 255, 255, 255]
    roughness-factor: 0.7
    metallic: 0.25
    emissive-strength: 1.5
    tiling: 1
    two-sided: false
suns:
  - map: "maps/coast to coast.tnt"
    direction: [192, 224, 160]
```

### The build script (`build-ridge-commander.py`)

Save this script **outside** the `ridge-commander` folder. It uses only the
Python 3 standard library, reads no game files, and writes `oagfx.yaml`,
all five 64×64 `rgba8` textures and `objects3d/armcom.glb` into
`ridge-commander/`:

```python
#!/usr/bin/env python3
"""Generate the worked-example graphics pack in ./ridge-commander/."""

import json
import struct
from pathlib import Path

PACK = Path("ridge-commander")
EDGE = 64

MANIFEST = """\
oagfx: 1
id: ridge-commander
name: Ridge Commander
version: "1.0"
author:
  name: Ridge Workshop
description: Original commander torso texture, surface maps and high-detail model.
priority: 10
licence: GPL-3.0-only. Original work of Ridge Workshop.
tags: [units]
assets:
  - original: glow
    file: textures/glow.rgba
    role: texture
    format: rgba8
    width: 64
    height: 64
  - original: glow-normal
    file: textures/glow-normal.rgba
    role: texture
    format: rgba8
    width: 64
    height: 64
  - original: glow-rough
    file: textures/glow-rough.rgba
    role: texture
    format: rgba8
    width: 64
    height: 64
  - original: glow-emissive
    file: textures/glow-emissive.rgba
    role: texture
    format: rgba8
    width: 64
    height: 64
  - original: glow-team
    file: textures/glow-team.rgba
    role: texture
    format: rgba8
    width: 64
    height: 64
  - original: objects3d/armcom.3do
    file: objects3d/armcom.glb
    role: model
materials:
  - original: glow
    base: glow
    normal: glow-normal
    roughness: glow-rough
    emissive: glow-emissive
    team-colour: glow-team
    base-colour: [255, 255, 255, 255]
    roughness-factor: 0.7
    metallic: 0.25
    emissive-strength: 1.5
    tiling: 1
    two-sided: false
suns:
  - map: "maps/coast to coast.tnt"
    direction: [192, 224, 160]
"""

# Every piece of objects3d/armcom.3do with half-extents (hx, hy, hz) in map pixels.
PIECES = (
    ("ground", (0.2, 0.2, 0.2)),
    ("pelvis", (4.5, 2.5, 3.5)),
    ("lthigh", (2.0, 4.0, 2.0)),
    ("lleg", (2.2, 5.0, 2.5)),
    ("rthigh", (2.0, 4.0, 2.0)),
    ("rleg", (2.2, 5.0, 2.5)),
    ("torso", (6.0, 5.5, 4.5)),
    ("ruparm", (2.0, 3.0, 2.0)),
    ("biggun", (1.6, 1.6, 5.5)),
    ("rbigflash", (0.2, 0.2, 0.2)),
    ("luparm", (2.0, 3.0, 2.0)),
    ("nanolath", (1.5, 1.5, 5.0)),
    ("lfirept", (0.2, 0.2, 0.2)),
    ("nanospray", (0.2, 0.2, 0.2)),
    ("head", (3.0, 2.5, 3.0)),
)

# 12 triangles (36 indices) forming a closed box from 8 corners.
BOX_INDICES = (
    0, 1, 2, 0, 2, 3,  # -Z
    4, 6, 5, 4, 7, 6,  # +Z
    0, 4, 5, 0, 5, 1,  # -Y
    3, 2, 6, 3, 6, 7,  # +Y
    0, 3, 7, 0, 7, 4,  # -X
    1, 5, 6, 1, 6, 2,  # +X
)


def box_vertices(hx: float, hy: float, hz: float) -> tuple[tuple[float, float, float], ...]:
    return (
        (-hx, -hy, -hz), (hx, -hy, -hz), (hx, hy, -hz), (-hx, hy, -hz),
        (-hx, -hy,  hz), (hx, -hy,  hz), (hx, hy,  hz), (-hx, hy,  hz),
    )


def write_textures() -> None:
    base = bytearray(EDGE * EDGE * 4)
    normal = bytearray(EDGE * EDGE * 4)
    rough = bytearray(EDGE * EDGE * 4)
    emissive = bytearray(EDGE * EDGE * 4)
    team = bytearray(EDGE * EDGE * 4)

    for y in range(EDGE):
        for x in range(EDGE):
            at = (y * EDGE + x) * 4
            border = x < 4 or y < 4 or x >= EDGE - 4 or y >= EDGE - 4
            seam = abs(x - EDGE // 2) <= 1 or abs(y - EDGE // 2) <= 1
            vent = (20 <= x < 44) and (26 <= y < 38) and (y % 4 < 2)
            stripe = 8 <= x < 14 and 8 <= y < EDGE - 8

            # Base colour (sRGB rgba8): cool slate plate with dark seams and bright vents.
            if border or seam:
                br, bg, bb = 48, 54, 64
            elif vent:
                br, bg, bb = 220, 170, 60
            else:
                br, bg, bb = 112 + (x % 8) * 2, 124 + (y % 8) * 2, 142
            base[at : at + 4] = bytes((br, bg, bb, 255))

            # Normal map (128 = 0): bevelled edges tilt outward; flat plate faces +Y.
            nx, ny, nz = 128, 255, 128
            if x < 4:
                nx, ny = 64, 210
            elif x >= EDGE - 4:
                nx, ny = 192, 210
            elif y < 4:
                nz, ny = 64, 210
            elif y >= EDGE - 4:
                nz, ny = 192, 210
            normal[at : at + 4] = bytes((nx, ny, nz, 255))

            # Roughness map (R channel): smooth trim (64), matte seams (230), mid plate (150).
            rv = 230 if seam else (64 if border else 150)
            rough[at : at + 4] = bytes((rv, rv, rv, 255))

            # Emissive map (RGB): warm amber glow on the central vents only.
            if vent:
                emissive[at : at + 4] = bytes((255, 180, 40, 255))
            else:
                emissive[at : at + 4] = bytes((0, 0, 0, 255))

            # Team-colour mask (R channel): full team colour on the left stripe.
            tv = 255 if stripe else 0
            team[at : at + 4] = bytes((tv, tv, tv, 255))

    tex_dir = PACK / "textures"
    tex_dir.mkdir(parents=True, exist_ok=True)
    (tex_dir / "glow.rgba").write_bytes(base)
    (tex_dir / "glow-normal.rgba").write_bytes(normal)
    (tex_dir / "glow-rough.rgba").write_bytes(rough)
    (tex_dir / "glow-emissive.rgba").write_bytes(emissive)
    (tex_dir / "glow-team.rgba").write_bytes(team)


def write_model() -> None:
    blob = bytearray()
    views = []
    accessors = []
    meshes = []
    nodes = []

    def add_box(name: str, half_extents: tuple[float, float, float],
                translation: list[float] | None = None) -> int:
        # Vertex positions (FLOAT VEC3) in their own bufferView.
        v_offset = len(blob)
        for vx, vy, vz in box_vertices(*half_extents):
            blob.extend(struct.pack("<3f", vx, vy, vz))
        v_view = len(views)
        views.append({"buffer": 0, "byteOffset": v_offset, "byteLength": 8 * 12})
        v_acc = len(accessors)
        accessors.append({
            "bufferView": v_view,
            "componentType": 5126,  # FLOAT
            "count": 8,
            "type": "VEC3",
        })

        # Triangle indices (UNSIGNED_SHORT SCALAR) in their own bufferView.
        i_offset = len(blob)
        for idx in BOX_INDICES:
            blob.extend(struct.pack("<H", idx))
        while len(blob) % 4 != 0:
            blob.append(0)
        i_view = len(views)
        views.append({"buffer": 0, "byteOffset": i_offset, "byteLength": len(BOX_INDICES) * 2})
        i_acc = len(accessors)
        accessors.append({
            "bufferView": i_view,
            "componentType": 5123,  # UNSIGNED_SHORT
            "count": len(BOX_INDICES),
            "type": "SCALAR",
        })

        mesh_index = len(meshes)
        meshes.append({
            "primitives": [{"attributes": {"POSITION": v_acc}, "indices": i_acc, "mode": 4}]
        })
        node = {"name": name, "mesh": mesh_index}
        if translation is not None:
            node["translation"] = translation
        node_index = len(nodes)
        nodes.append(node)
        return node_index

    roots = []
    torso_index = -1
    for name, extents in PIECES:
        idx = add_box(name, extents)
        roots.append(idx)
        if name == "torso":
            torso_index = idx

    # Extra unbound detail node parented to torso (not listed in scenes[0].nodes).
    crest_index = add_box("torso_crest", (2.5, 1.5, 3.0), translation=[0.0, 6.5, 0.0])
    nodes[torso_index]["children"] = [crest_index]

    doc = {
        "asset": {"version": "2.0"},
        "scene": 0,
        "scenes": [{"nodes": roots}],
        "nodes": nodes,
        "meshes": meshes,
        "accessors": accessors,
        "bufferViews": views,
        "buffers": [{"byteLength": len(blob)}],
    }
    json_bytes = json.dumps(doc, separators=(",", ":")).encode("utf-8")
    while len(json_bytes) % 4 != 0:
        json_bytes += b" "
    while len(blob) % 4 != 0:
        blob.append(0)

    total = 12 + 8 + len(json_bytes) + 8 + len(blob)
    glb = bytearray()
    glb += b"glTF" + struct.pack("<3I", 2, total, len(json_bytes)) + b"JSON" + json_bytes
    glb += struct.pack("<I", len(blob)) + b"BIN\x00" + blob

    model_dir = PACK / "objects3d"
    model_dir.mkdir(parents=True, exist_ok=True)
    (model_dir / "armcom.glb").write_bytes(glb)


def main() -> None:
    PACK.mkdir(parents=True, exist_ok=True)
    (PACK / "oagfx.yaml").write_text(MANIFEST, encoding="utf-8")
    write_textures()
    write_model()
    print(f"Wrote {PACK}/")


if __name__ == "__main__":
    main()
```

## 7. Packing and checking the pack

From the folder that holds `build-ridge-commander.py` and
`ridge-commander/`, generate the files, pack the folder into a `.oagfx`
archive and run the installer's check on it:

```sh
python3 build-ridge-commander.py
oa-tool pack ridge-commander
oa-tool check ridge-commander-1.0.oagfx
```

`oa-tool pack FOLDER [--out FILE] [--force]` reads `oagfx.yaml`, writes the
manifest first and every other file in byte order with fixed timestamps
(so the same inputs produce the same SHA-256), and verifies the written
archive through the installer before reporting success. Without `--out`,
the file is named `<id>-<version>.oagfx` in the current folder. Do not pass
`--game-dir`: that option is for map packs and is a usage error on a
graphics pack.

`oa-tool check FILE.oagfx [--json]` runs the installer's exact checks and
prints the facts a registry catalogue lists, ending in `result: ok` (exit
0) or `result: refused` (exit 1). For the worked example above, the check
reports:

```text
check: 1
ok: true
problems: []
warnings: []
file: ridge-commander-1.0.oagfx
kind: oagfx
id: ridge-commander
name: Ridge Commander
version: 1.0
revision: null
size: ...
sha256: ...
unpacked_size: 91295
files: 7
supportedGames: ["totala"]
requiredExpansions: []
result: ok
```

## 8. Installing and testing in Full 3D

To install the pack:

- while iterating, copy the unpacked `ridge-commander/` folder directly
  into your player folder's `Graphics/` directory
  (`Documents/Open Annihilation/Graphics/ridge-commander/`; see "Where it
  keeps its files" in the
  [installation guides](../installation/macos.md#where-it-keeps-its-files));
  or
- to test the packed `.oagfx` through the game's installer, start the game
  with `open-annihilation --open ridge-commander-1.0.oagfx`, which prompts
  on the main menu to install it into `Graphics/`. (Published `.oagfx`
  packs in a registry can also be installed from the in-game
  [Library](../library.md).)

`.oagfx` files are not yet registered for double-clicking in Finder or
Explorer, dragging onto the game window, or passing as a bare command-line
argument.

Then test it in the game:

1. Open **Settings › Graphics** and set the renderer to **Full 3D**.
   This lets you check the replacement textures as well as the model.
   A machine at the 256 MB graphics floor does not reach Full 3D. Software
   and Hardware 2D draw a pack's models, with the pictures their `surfaces`
   name and the owner's colour, in the game's palette colours, and nothing
   else of it
   ([What each renderer draws from a pack](graphics-pack-standard.md#what-each-renderer-draws-from-a-pack)).
2. Start a skirmish on **Coast to Coast** playing Arm. The Arm Commander
   spawns immediately with the replacement model: its `torso`,
   `torso_crest` and `nanospray` draw with the replacement `glow` texture,
   and Coast to Coast matches the `suns` entry so the normal, roughness,
   emissive and team-colour maps are lit.
3. Check the game's standard error output for pack lines:
   - A loaded model logs:
     `open-annihilation: graphics pack ridge-commander: objects3d/armcom.3do: drawn from the pack's model, 128 points`
   - Any refused pack, asset, material, sun or shader logs one line of the
     form `open-annihilation: graphics pack PACK: PART: WHY` and falls back
     to the game's own art for that part alone while everything else in the
     pack still draws
     ([When a pack cannot be read](graphics-pack-standard.md#when-a-pack-cannot-be-read)).

When several packs replace the same `original`, the pack with the higher
`priority` (-1000 to 1000, default `0`) wins; at equal priority, the pack
installed later wins.

## 9. Writing a unit shader

A unit shader (an **OAShader**) changes how Full 3D colours a unit,
fragment by fragment, on the graphics card. Like every other part of a
graphics pack, a shader reads only what the picture draws and writes only
the picture: it never changes the simulation, a saved game, or what network
play compares.

### 9.1 Folder layout and listing in `oagfx.yaml`

Each shader lives in its own sub-folder inside your pack folder, holding
two files: its manifest `oashader.yaml` and one `.glsl` source file beside
it. List your shader folders under `shaders` in `oagfx.yaml`, in the order
you want them tried (at most 16 folders, each a package path unique against
every asset `file` path and every other shader folder):

```yaml
shaders:
  - shaders/predator-cloak
  - shaders/damage-flash
```

```text
my-pack/
  oagfx.yaml
  shaders/
    predator-cloak/
      oashader.yaml
      predator-cloak.glsl
    damage-flash/
      oashader.yaml
      damage-flash.glsl
```

The shader folder is self-contained: the same folder, unchanged, works
inside a mod's carried pack (`bundledPackages`) and is the layout a
standalone `.oashader` package uses.

### 9.2 Writing `oashader.yaml`

`oashader.yaml` uses the same strict YAML as `oagfx.yaml` (UTF-8, one
document, no anchors, aliases, tags, merge keys or block scalars), up to
64 KiB and 256 values. Any key not listed below is refused:

| Key | Required | What it holds |
| --- | --- | --- |
| `oashader` | yes | `1` |
| `id` | yes | lower-case kebab-case, 1 to 64 bytes |
| `name` | yes | 1 to 64 bytes on one line (no control character) |
| `version` | yes | quoted version string, such as `"1.0"` |
| `author` | yes | a mapping; `name` is required (1 to 128 bytes) and `email` is optional |
| `licence` | yes | 1 to 2000 bytes; a line feed is allowed |
| `description` | no | 1 to 2000 bytes; a line feed is allowed |
| `stage` | yes | `unit` (the only stage this standard defines) |
| `draws` | no | which drawn units it takes: `all` (default, every unit), `cloaked` (a unit drawn cloaked), `damaged` (a unit hit within the last eight seconds, while `oa_damage` is above `0`) or `unfinished` (a unit still being built) |
| `source` | yes | file name of the GLSL source beside `oashader.yaml`: lower case `a`–`z`, `0`–`9`, `-`, `_` and `.`, ending in `.glsl`, at most 64 bytes |
| `inputs` | no | list of inputs from [Section 9.4](#94-inputs-and-namesidetag-macros) that the source reads, each named once; omit the key if the source reads none |

### 9.3 Writing the `.glsl` body

The source file is **GLSL 4.50, core profile** (Vulkan rules), and holds
only the **body** of the fragment stage. The engine writes `#version 450`,
every declared input and output, and `main`. Your file must define one
entry point:

```glsl
vec4 oa_unit_colour(vec4 standard);
```

- `oa_unit_colour` runs once for each visible fragment of a unit the shader
  draws. A fragment that the standard look leaves clear is never handed to
  the function.
- `standard` is the colour the game's standard look gives that fragment
  (already lit, tinted under water and faded by fog), in **straight alpha**
  — the picture's coverage multiplied by the unit's opacity (`0.5` for a
  cloaked unit).
- The returned `vec4(r, g, b, a)` uses values from `0` to `1` in straight
  alpha, blended over the picture as `colour * alpha + scene * (1 - alpha)`.
- `discard` draws nothing at that fragment.
- You may declare your own helper functions, `const` values and `#define`
  macros.

The checker refuses any source that breaks these rules, naming the file and
line:

- any byte that is not printable ASCII, tab, line feed or carriage return
  (including inside comments);
- any preprocessor directive other than `#define`, `#undef`, `#if`,
  `#ifdef`, `#ifndef`, `#elif`, `#else` and `#endif`;
- the qualifiers `layout`, `uniform`, `buffer`, `shared`, `attribute` and
  `varying`, and `in`, `out` or `inout` outside a function's parameter list;
- any `gl_` identifier other than `gl_FragCoord` and `gl_FrontFacing`;
- any identifier beginning `oa_` or `OA_` not defined by the standard, or
  any `oa_` input that `oashader.yaml`'s `inputs` does not list;
- more than 32 distinct tags named with `OA_TAG`;
- a source missing `oa_unit_colour`, an empty source, or a source larger
  than 256 KiB.

When Full 3D compiles a shader, it compiles it twice: first against the
standard interface alone (so any undefined name fails at your source's own
line), and then inside the game's own unit stage (so a name collision with
the game's stage is reported cleanly).

### 9.4 Inputs and name/side/tag macros

Every input is read-only and comes from the unit as the picture draws it.
A shader receives only units the player's view draws: units hidden by fog
of war or unspotted enemy cloak are never drawn or shaded.

| `inputs` key | GLSL name | Type | What it holds |
| --- | --- | --- | --- |
| `health` | `oa_health` | `float` | current health divided by the unit type's maximum, `0` to `1` |
| `build` | `oa_build` | `float` | build progress, `0` to `1` (`1` once finished) |
| `cloaked` | `oa_cloaked` | `bool` | `true` when the unit is drawn cloaked |
| `veterancy` | `oa_veterancy` | `uint` | veterancy level under the match's veterancy rule (in 3.1c, one level per 5 kills) |
| `team-colour` | `oa_team_colour` | `vec3` | the owner's colour (red, green, blue, `0` to `1`), matching radar colour |
| `side` | `oa_side` | `uint` | hashed number of the unit type's side (compare with `OA_SIDE`) |
| `unit-name` | `oa_unit_name` | `uint` | hashed number of the unit type's name from its unit file (compare with `OA_NAME`) |
| `tags` | `oa_tags` | `uint` | bit `n` is set when the unit type carries the source's `n`-th tag (test with `OA_TAG`) |
| `damage` | `oa_damage` | `float` | `1` at a hit, falling linearly to `0` over 8 seconds of match time |
| `time` | `oa_time` | `float` | seconds of match time (freezes while paused) |
| `world` | `oa_world` | `vec3` | the fragment's world position in map pixels: `x` east, `y` height, `z` south |
| `screen` | `oa_screen`, `oa_texel` | `vec2` | fragment position in the picture (`0` to `1` from the top-left), and one pixel's step in those units |
| `scene` | `oa_scene` | `sampler2D` | the scene drawn before shaded units; sample at `oa_screen` to read what lies behind the unit |

Because GLSL has no strings, unit names, sides and unit-file categories
reach your shader through three macros rewritten to unsigned integers
before compilation (each argument is 1 to 64 bytes of letters, digits, `_`
and `-`, matched ignoring ASCII case):

- `OA_NAME(name)` and `OA_SIDE(name)` expand to the 32-bit FNV-1a hash of
  the lower-cased name, matching `oa_unit_name` and `oa_side`.
- `OA_TAG(name)` expands to the single-bit mask assigned to that category
  from the unit's `.fbi` `Category` list (`KBOT`, `SHIP`, `LEVEL1`, etc.):
  the first tag your file mentions is bit 0, the next distinct one bit 1,
  up to 32 tags.

```glsl
// Requires inputs: [unit-name, side, tags, team-colour]
vec4 oa_unit_colour(vec4 standard) {
    bool arm_commander = oa_unit_name == OA_NAME(armcom);
    bool core_kbot = oa_side == OA_SIDE(core) && (oa_tags & OA_TAG(kbot)) != 0u;
    if (arm_commander || core_kbot) {
        return vec4(mix(standard.rgb, oa_team_colour, 0.25), standard.a);
    }
    return standard;
}
```

### 9.5 Worked examples: Damage Flash and Predator Cloak

The example pack in this tree ships two complete reference shaders under
`src/formats/graphics-pack/examples/example-units/shaders/`.

#### Damage Flash (`shaders/damage-flash`)

Manifest (`shaders/damage-flash/oashader.yaml`):

```yaml
oashader: 1
id: damage-flash
name: Damage Flash
version: "1.0"
author:
  name: The Open Annihilation Authors
licence: GPL-3.0-only. Original work of the Open Annihilation Authors.
description: A unit throbs slightly brighter as it takes damage.
stage: unit
draws: damaged
source: damage-flash.glsl
inputs: [damage, time, health]
```

Source (`shaders/damage-flash/damage-flash.glsl`):

```glsl
// The flash's weight at a hit, before the pulse and the health.
const float flash_strength = 0.45;
// Four pulses a second, in radians a second.
const float pulse_rate = 25.1327;
// The most of the flash's colour a fragment takes.
const float flash_most = 0.6;
// The flash's colour: warm white.
const vec3 flash_colour = vec3(1.0, 0.92, 0.85);

vec4 oa_unit_colour(vec4 standard) {
    // oa_damage falls from 1 to 0 over eight seconds; its sixth power is
    // down to a fifth after two.
    float fade = pow(oa_damage, 6.0);
    float pulse = 0.6 + 0.4 * sin(oa_time * pulse_rate);
    float weight = flash_strength * fade * pulse * (1.0 + 0.5 * (1.0 - oa_health));
    return vec4(mix(standard.rgb, flash_colour, clamp(weight, 0.0, flash_most)), standard.a);
}
```

What each part does:

1. `draws: damaged` restricts the shader to units hit within the last eight
   seconds (`oa_damage > 0`), leaving undamaged units on the standard card
   path and leaving cloaked units to any higher-priority `cloaked` shader.
2. `inputs: [damage, time, health]` declares the three inputs the source
   reads (`oa_damage`, `oa_time`, `oa_health`).
3. `pow(oa_damage, 6.0)` turns the 8-second linear decay into a sharp
   initial hit that fades out after roughly two seconds.
4. `0.6 + 0.4 * sin(oa_time * pulse_rate)` modulates the flash four times a
   second (`2 * pi * 4 ≈ 25.1327` rad/s) using match time so it pauses when
   the match is paused.
5. `1.0 + 0.5 * (1.0 - oa_health)` boosts the flash up to 1.5× on a nearly
   destroyed unit, clamped by `flash_most` so the unit never washes out
   completely.
6. `mix(standard.rgb, flash_colour, ...)` blends toward warm white while
   keeping `standard.a` unchanged.

#### Predator Cloak (`shaders/predator-cloak`)

`src/formats/graphics-pack/examples/example-units/shaders/predator-cloak`
shows how to read the scene behind a unit. Its `oashader.yaml` sets
`draws: cloaked` and `inputs: [world, time, screen, scene]`. In
`predator-cloak.glsl`, `oa_unit_colour` computes a two-axis ripple from
`oa_world` and `oa_time`, offsets `oa_screen` by up to `3.0 * oa_texel`
(three picture pixels), and samples `texture(oa_scene, place).rgb` to bend
the terrain and units behind the cloaked unit. It adds a subtle brightening
where the ripples crest and `0.03` of `standard.rgb`, then returns alpha
`standard.a > 0.0 ? 1.0 : 0.0` so the bent scene replaces the standard
half-opacity cloak wherever the unit covers a pixel.

### 9.6 Several packs and several shaders

Exactly **one** shader draws a given unit. The engine walks every compiled
shader in order and runs the first whose `draws` matches that unit:

1. the pack with the higher `priority` first;
2. at equal priority, the pack installed later first (a pack in `Graphics/`
   beats a mod's `bundledPackages` pack at equal priority);
3. within one pack, the shader listed earlier under `shaders` first.

A shader whose `draws` does not take a unit leaves that unit to the next
shader in order. For example, listing `shaders/predator-cloak`
(`draws: cloaked`) above `shaders/damage-flash` (`draws: damaged`) makes a
cloaked unit shimmer even if damaged, while a visible damaged unit flashes.

### 9.7 Testing a shader and reading its refusal line

1. Pack and check the pack with `oa-tool pack` and `oa-tool check`. That
   checks the pack layout (only `oashader.yaml` and `.glsl` files inside
   each listed shader folder) and that each shader file fits within the
   size caps.
2. Copy the pack folder into `Graphics/` (or install the `.oagfx` with
   `--open`), start the game in **Full 3D**, and trigger the unit state
   your `draws` key matches (for `damaged`, have one unit fire on another;
   for `cloaked`, turn on the Commander's cloak).
3. Watch standard error (or the game log) for refusal lines:
   - A bad `oashader.yaml` or a refused `.glsl` construct is caught when
     the pack is read and logs:
     `open-annihilation: graphics pack PACK: FOLDER: WHY; the shader is passed over`
   - A GLSL syntax, type, stage-collision or graphics-card error is caught
     the first time Full 3D draws and logs:
     `open-annihilation: graphics pack PACK: SHADER_ID: SOURCE:LINE: WHY; the shader is passed over and its units keep their own look`

A refused shader is skipped on its own: its units keep the standard look,
and every other shader, texture and model in the pack still draws.

### 9.8 Where shaders run and current limits

Full 3D compiles each shader on the player's machine the first time it
draws, producing SPIR-V for Vulkan 1.0 and Metal Shading Language 2.1 for
Metal. Keep these current limits in mind:

- **Metal output has not yet run on a real device.** The engine generates
  Metal Shading Language 2.1 (`main0`) and validates the generated source
  in automated checks, but it has not yet been tested on real Metal
  hardware.
- **A shaded unit shows above water.** Because shaded units are drawn in a
  pass after the finished scene (so they can sample `oa_scene`), a unit
  drawn by a shader appears over water rather than beneath it.
- **Full 3D only.** Software and Hardware 2D never run shaders. Total
  Annihilation: Kingdoms runs them from every camera, on a machine that can
  turn the view. Total Annihilation runs them while the camera is turned.

## 10. Whole-picture effects and bundling in a mod

Two more features extend how a pack works alongside textures, models and
unit shaders:

- **Whole-picture effects (`effects`).** Up to five named effects
  (`vignette`, `warm`, `cool`, `mono`, `sharpen`), each with an optional
  `strength` from `0` to `1` (default `1`), applied to the battlefield
  every frame in Full 3D. Software and Hardware 2D ignore
  `effects`. The highest-priority pack that lists `effects` replaces the
  whole list ([Effects](graphics-pack-standard.md#effects)).
- **Bundling inside a mod.** A mod profile (`oamod.yaml`) can list up to 16
  sub-folders of its own folder under `bundledPackages`, each a full
  graphics pack read only while that mod plays. At equal priority, a pack
  in the player's `Graphics/` folder overrides the mod's copy.
  `bundledPackages` never changes a mod's `sim_hash` or `full_hash`
  ([4.8 Packages a mod carries](oamod-standard.md#48-packages-a-mod-carries)).

## 11. Targeting Total Annihilation: Kingdoms

Leaving `supportedGames` out of `oagfx.yaml` defaults to `[totala]`. A pack
for Total Annihilation: Kingdoms names `kingdoms` (and `kingdoms-demo` if
it fits the demo as well):

```yaml
supportedGames: [kingdoms]
```

If the pack replaces content from the Iron Plague expansion, add
`requiredExpansions`:

```yaml
supportedGames: [kingdoms]
requiredExpansions: [iron-plague]
```

`iron-plague` is an expansion id, never a base-game id: writing it in
`supportedGames` is refused, and naming it in `requiredExpansions` requires
`kingdoms` in `supportedGames`.

Inspect a Kingdoms unit's `.3do` with the same `oa-tool list`,
`oa-tool extract` and inspection script from
[Section 1](#1-inspecting-an-original-unit) (`oa-tool` reads both HPI v1
and HPI v2 archives). Examples of stored names in Kingdoms:

| Target | Base game (`kingdoms`) | Iron Plague (`requiredExpansions: [iron-plague]`) |
| --- | --- | --- |
| Face texture | `tuniclogo4` | `creonpad` |
| Model | `objects3d/araarch.3do` | `objects3d/creacad.3do` |
| Feature or sprite | `aratree01` | `cavbones01` |
| Map | `maps/inner circle.tnt` | `maps/alkhest quadrille.tnt` |

For a Kingdoms example, see
[Kingdoms enhanced models](../graphics-packs/playing-with-graphics-packs.md#kingdoms-enhanced-models).
To check a replacement Lodestone, try it in Software, Hardware 2D and
Full 3D. Check its [team colours](#giving-a-model-its-own-pictures-and-team-colours)
with two different owners.

**Current status in Kingdoms:** Full 3D draws a pack's texture
replacements, covering terrain, sprite pictures and shaders from every
camera. A map's sun lights units from every camera, and casts shadows
while the camera is turned. A texture that carries a team's logo keeps the game's own picture. A sprite takes the name of its
sequence, such as `mediflame` for a flame on a burning tree. The `effects`
list is accepted and checked, and Kingdoms does not draw it yet.

For a map's covering terrain picture, supply one `rgba8` picture sized
`(tiles * 32 * scale)` on each side (`scale` 1, 2, 3 or 4) fitting within
192 MiB; see [Covering picture](graphics-pack-standard.md#covering-picture).

## 12. Troubleshooting and publishing

### Common refusals

| Symptom | Cause and fix |
| --- | --- |
| `outside_layout` or stray file refused by `oa-tool pack` / `check` | Remove any file not listed in `oagfx.yaml` (scripts, `.png` sources, `README.md`, or a `.oagfx` packed inside the folder) and run `oa-tool pack` from outside the folder. |
| `expected N bytes` on a texture | The raw file is not `width * height * bytes_per_pixel` bytes. Remove any image header or row padding and verify `width`, `height` and `format`. |
| Replacement texture does not appear on a replacement model | Run the inspection script from [Section 1](#1-inspecting-an-original-unit) and check each piece's `common=` face. A replacement model only draws each piece's most common visible face (or the model's most common face on pieces with none). |
| Surface maps have no visible effect | Check all four: (1) each map is listed in `assets` with `format: rgba8`, (2) the played map's exact stored path is in `suns`, (3) `emissive-strength` is above `0` for an emissive map, and (4) the renderer is **Full 3D**. |
| Replacement model falls back to the shipped model | Read the `graphics pack ...` log line. Common causes: a missing piece name, Draco compression or another required glTF extension, a skin or morph target, a child node also listed as a scene root, or a shared `bufferView` without `byteStride`. |
| Unit shader does not run or falls back to standard look | Check the `graphics pack PACK: ...` line in standard error for the exact file and line. Common causes: an `oa_` input not listed in `inputs`, a disallowed directive or qualifier, missing `oa_unit_colour`, `draws` not matching the tested unit state, a higher-priority shader taking the unit first, or running outside **Full 3D**. |
| Refused on install as for another game | Add the target game id to `supportedGames` (`totala`, `totala-demo`, `kingdoms`, `kingdoms-demo`). |
| Reserved `id` refused | Do not start `id` with `own-` and do not use a Windows device name. |

### Publishing

Run `oa-tool check --json ridge-commander-1.0.oagfx` to obtain the exact
`size`, `sha256`, `supportedGames` and `requiredExpansions` fields a
registry catalogue entry needs. See [Packages](../registries/packages.md)
and [the Library](../library.md) for registry layout and distribution.
