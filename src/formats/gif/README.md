# GIF pictures

Reads GIF files: the logical screen and its global palette, image
descriptors with optional local palettes, graphic control, plain text,
comment and application extensions, and the counted sub-blocks those
extensions carry. Each image is expanded through the variable-width
dictionary codes and composed onto a full screen of samples packed by
the caller's `PackSample`, honouring disposal, transparency and the
four interlace passes, and appended as a frame record to the caller's
frame range.

Target `oa-formats-gif`, header `oa/formats/gif.hpp`, namespace
`oa::formats::gif`.

## Entry points

- `read_gif` reads a whole file through its trailer.
- `read_screen`, `read_descriptor` and `read_control` read one header
  block each; `read_text`, `read_comment` and `read_application` read
  one extension, and `read_subblocks` gathers its counted blocks.
- `decode_image` composes one image; `init_lzw`, `decode_lzw`,
  `read_counted_block` and `read_bits` drive the dictionary expansion.

## State

The caller owns the block store (`Blocks`), the frame range
(`Frames`) and the decoder record (`Lzw`). Frame playback — which
frame is shown and when it advances — is the caller's, not this
reader's.
