# JPEG pictures

JPEG pictures for Kingdoms terrain and the pictures of units and weapons.

Target `oa-formats-jpeg`, header `oa/formats/jpeg.hpp`, namespace
`oa::formats::jpeg`. The entry point is `decode`. It reads one picture from
memory and does not open files.

A picture is drawn with the fast integer transform, plain upsampling and no
block smoothing. An empty palette leaves red, green and blue, or one grey
byte. A palette of 768 bytes is 256 colours, red then green then blue, and
the picture is drawn as one index per pixel with Floyd-Steinberg dithering.

`width` and `height` are the picture's own size. `bytes_per_row` is the
bytes of one drawn row. `color_components` is 1 or 3 and stays 3 when a
colour picture is drawn as indices. A one-component picture drawn with a
palette comes back as indices into a grey ramp the library builds, not into
the colours that were passed in. A refusal returns the reason and no
pixels, and does not throw.

Limits: `max_dimension` (4096) on each side, `max_components` (4) and
`max_pixel_bytes`. The claimed width, height and component count are
refused after the header is read and before the picture is drawn, so a
refusal does not store coefficients. A progressive picture at the 4096
limit may use about 200 MB of coefficient storage while it is drawn. A
picture that reads past its last byte starts again at the first byte, and
one that does that more than four times is refused, so a truncated file
ends. A marker that asks to skip past the last byte is refused. A palette
that is not empty and not 768 bytes is refused.

The decoder is IJG libjpeg 6b, compiled as the static library
`oa-formats-jpeg-ijg` from `third_party/libjpeg`. Those files are compiled
with warnings off, hidden symbols and the portable floating-point settings.
The encoder sources are compiled into the test only. The stdio reader is
not compiled, and the library that draws pictures does not link the encoder.

Tests: `formats-jpeg` draws a small picture and refuses an empty buffer, a
file that is not a picture, a truncated file, a marker that skips past the
last byte, a progressive picture whose claimed size is past the limit (the
refusal stays within a few megabytes) and a palette of the wrong length.
`kingdoms-jpeg-sweep-data` draws every JPEG in the Kingdoms installation
and checks twenty terrain pictures, with the Aramon palette, and the
progressive build picture `vermana.jpg` against recorded bytes.
