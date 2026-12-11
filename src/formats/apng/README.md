# Animated PNG pictures

Writes animated PNG (APNG) files of 8-bit palette frames. The engine writes
the minimap movie of a headless match with it
([`--minimap-movie`](../../../docs/command-line.md#--minimap-movie-and---minimap-track)).
Browsers and common image viewers play the files; a viewer that knows no
animation shows the first frame, which is the file's PNG image.

Target `oa-formats-apng`, header `oa/formats/apng.hpp`, namespace
`oa::formats::apng`. It links the project's zlib and nothing of the engine.

## Entry points

- `Writer::start` takes a `MovieHeader`: the size (1 to `max_side` a side),
  the palette (1 to 256 colours), an optional kept index, the delay unit
  (delay units in a second) and how often the movie plays
  (`plays_for_ever` loops it).
- `Writer::add_frame` takes the next frame, width times height palette
  indices, and its delay in delay units.
- `Writer::hold_last` sets the last stored frame's delay, such as a longer
  hold at the end of a movie that loops.
- `Writer::finish` writes the file. `frame_count` and `stored_bytes` say
  what the file will hold. `last_refusal` and `refusal_text` say why a call
  refused its input.

## The file

The chunks are the signature, `IHDR` (8-bit palette, no interlace),
`PLTE`, `tRNS` when there is a kept index, `acTL` (the frame count and the
plays), then for each frame an `fcTL` and its data: the first frame's in
`IDAT`, every later one's in `fdAT`, at most 1 MiB a chunk, and `IEND`.
`fcTL` and `fdAT` share one sequence count from 0. Every frame disposes of
nothing (`dispose_op` 0). Rows carry filter type 0, as PNG advises for
palette pictures, and each frame's rows are deflated by zlib at its
tightest.

## Invariants

- The first frame is stored whole and replaces the canvas (`blend_op` 0).
- A later frame is stored as the smallest rectangle that holds every pixel
  that changed from the frame before. With a kept index, that entry is
  transparent (its `tRNS` alpha is 0, and every entry before it 255), the
  frame is laid over the one before (`blend_op` 1) and each unchanged pixel
  of the rectangle is stored as the kept index; without one, the rectangle
  is stored as it is and replaces what was there.
- A frame equal to the one before adds its delay to that frame, up to
  `max_frame_delay`; past it, it is stored as one unchanged pixel.
- No frame may hold the kept index or an index past the palette; such a
  frame, a delay of 0 and a frame of the wrong size are refused, and the
  movie stays as it was.
- The writer holds the deflated frames in memory and opens no file.

## Tests

`apng-writer` splits the files it writes into chunks and checks each CRC,
the chunk order and the sequence numbers, plays every frame back through
zlib to the picture it was given, reads the first frame with the engine's
PNG reader, checks the changed rectangles, merged and held frames, that two
moving marks over a large picture stay small, and the refusals.
`apng-decoders` (`tools/check_apng_decoders.py`) has that test write its
movies to a folder and plays each through `tools/apng_reader.py`, through
Pillow frame by frame, comparing every pixel, and through ffprobe, counting
the frames it decodes. It skips when neither Pillow nor ffprobe is
installed.

## Limitations

Only 8-bit palette frames are written, with no interlace and no
`dispose_op` other than 0. The writer reads no APNG.
