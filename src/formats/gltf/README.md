# glTF binary models

A reader for glTF 2.0 binary (`.glb`) files. Presentation uses it for a
high-detail stand-in for a shipped model. The library does not open files
and does not draw: `load_binary` reads one byte span and returns nodes,
meshes and the scene roots, or the first error.

Target `oa-formats-gltf`, header `oa/formats/gltf.hpp`, namespace
`oa::formats::gltf`.

## What a file may hold

The span is the whole file. Its length word must equal the span's size.
The first chunk is JSON. The next chunk, when the model has bytes, is the
only buffer (`BIN`). A later chunk of any other type is skipped when it
fits. A second JSON chunk or a second binary chunk is refused. Every chunk
length is a multiple of four and is checked against the bytes still in the
span before the chunk is read.

The JSON the reader accepts:

- `asset.version` is exactly `2.0`. `minVersion`, when present, is `2.0`.
- `extensionsRequired`, when present, is empty.
- At most one buffer. It has no URI, and its `byteLength` is no longer than
  the binary chunk. Bytes past that length, including chunk padding, are
  not part of the buffer.
- Buffer views and accessors name that buffer. A sparse accessor is
  refused. Every accessor is range-checked against its view, including an
  accessor no mesh uses. A view shared by two accessors must set
  `byteStride`.
- Meshes are triangle lists (`mode` 4, or omitted). `POSITION` is a
  `FLOAT` `VEC3`. Indices, when present, are `UNSIGNED_BYTE`,
  `UNSIGNED_SHORT` or `UNSIGNED_INT` scalars, and each index names a
  vertex of that primitive. A primitive that names morph targets
  (`targets`) is refused.
- A node may name children, one mesh, and either a translation, rotation
  and scale, or a column-major matrix. The matrix excludes the other
  three, and its last row is `0, 0, 0, 1`. A node that names a skin is
  refused. A node with two parents, a node that is its own ancestor, a
  scene root that is also a child, and a scene that lists a node twice
  are refused.
- The scene is the `scene` index, or the first scene when the index is
  omitted. With no scenes, the roots are the nodes that no node names as a
  child. Only those roots, and the nodes reached from them through
  `children`, are the model that is drawn.
- `animations`, `cameras`, `textures` and `images` are ignored. An image
  URI is never followed. Positions are copied. Normals, tangents and vertex
  colours are not.

`load_binary` takes a `Detail`. `Detail::shape`, the default, looks at
nothing else: `materials`, `material` and `TEXCOORD_0` may hold anything.
`Detail::surfaces` reads those three as well:

- At most `max_materials` (256) materials, each an object with an optional
  `name` of at most `max_name_bytes` and an optional `alphaMode`. `OPAQUE` is
  the default, `MASK` sets `cut_out`, and `BLEND` or any other value is
  refused. `alphaCutoff`, `doubleSided` and every picture of a material are
  not read.
- A primitive's `material` names one of them. Without one it is
  `no_material`.
- `TEXCOORD_0` is a `VEC2` of `FLOAT`, or of `UNSIGNED_BYTE` or
  `UNSIGNED_SHORT` with `normalized` true, one pair for each position. It is
  copied in 16.16: `unit` is the picture's whole width or height. A
  primitive without it has no coordinates.

Whether a primitive needs a material or coordinates is the caller's rule:
`model_surface_problem` in `src/formats/graphics-pack` is a pack's.

Positions, translations, rotations and scales are signed 16.16 fixed
point: `unit` (65536) is one file unit. A value that is not finite, or
that does not fit, is refused. A JSON number is rounded to the nearest
step, ties to even, however many digits it was written with. Decimal text
and binary32 bits of the same dyadic (1, 1/2, 1/4, 1/8, 3/8) agree.

Counts are refused before a buffer is sized for them. A JSON chunk longer
than `max_json_bytes` (4 MiB), or one with more than `max_json_values`
(262144) values, is refused before it is parsed. The value bound is the
memory bound. A dense tree peaks at about 160 bytes a value, so a chunk
at that bound peaks near 40 MB, which is the most memory one file can
make the reader use. The JSON reader only limits how deep a text may
nest; it does not limit how many values it builds, so the bound is
applied here. The other limits are `max_nodes`, `max_meshes`,
`max_materials`, `max_primitives`, `max_accessors`, `max_buffer_views`, `max_children`,
`max_name_bytes`, `max_vertices`, `max_vertices_total`, `max_indices_total`
and `max_accessor_count`.

An empty `indices` list means the positions are already in triangle order.
