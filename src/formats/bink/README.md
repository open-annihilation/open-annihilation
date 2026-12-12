# Bink pictures

Decodes a Bink f movie into the picture a player sees. Each frame is packed
blue, green, red and a zero byte, one pixel after another, `width` pixels
wide. Sound packets sit in front of each picture and are skipped.

The library does not open files. `Reader::open` takes the bytes of a whole
movie. `Reader::decode` draws frame 0, then frame 1, and so on. A later frame
is allowed: the frames in between are drawn because the picture copies from
them. Asking for the frame just drawn paints it again. Asking for an earlier
frame starts again from frame 0.

`Movie` reports the width, height, frame count, frame rate and how many sound
tracks are present. A version other than f, a transparency plane, or any
other flag is refused. Sizes above `Limits` are refused. A frame whose bytes
are not in the span returns a short-file error; earlier frames of that movie
still draw.

Block kinds counted on `Reader::blocks` are how each 8 by 8 cell was drawn:
a copy, a 16 by 16 cell, motion, a colour run, motion plus a correction, an
intra block, a solid colour, motion plus a coded difference, a two-colour
pattern, or raw colours.

## Tests

`formats-bink` checks a blank 8 by 8 picture and refuses short or ill-formed
bytes. `kingdoms-bink-sweep-data` draws the movies in a Kingdoms installation
and skips when that installation is not set.
