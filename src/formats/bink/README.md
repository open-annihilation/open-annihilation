# Bink pictures

Decodes a Bink f movie into the picture a player sees, and into interleaved
signed 16-bit samples for each sound track. Each frame is packed blue, green,
red and a zero byte, one pixel after another, `width` pixels wide. Sound
packets sit in front of each picture.

`Reader::open` takes the bytes of a whole movie, or a callback that reads a
slice of the movie at an offset. The callback form keeps the frame index and
one frame packet, not the whole file. `Reader::decode` draws frame 0, then
frame 1, and so on. A later frame is allowed: the frames in between are
decoded because the picture copies from them, and only the requested frame is
painted. Asking for the frame just drawn paints it again, with the same
samples. Asking for an earlier frame starts again from frame 0, and the sound
starts again too.

`join` concatenates a movie that was stored as pieces of one mebibyte. The
first piece holds the header. Every earlier piece is exactly that long, and
the header's file-size word plus 8 is the sum of the pieces.

`Movie` reports the width, height, frame count, frame rate and how many sound
tracks are present. `Frame::sound` holds each track's rate, channel count and
samples. A version other than f, a transparency plane, or any other flag is
refused. Sizes above `Limits` are refused; the default limits are the size of
the movies the game ships. A frame whose bytes are not in the file returns a
short-file error; earlier frames of that movie still draw.

Block kinds counted on `Reader::blocks` are how each 8 by 8 cell was drawn:
a copy, a 16 by 16 cell, motion, a colour run, motion plus a correction, an
intra block, a solid colour, motion plus a coded difference, a two-colour
pattern, or raw colours.

## Tests

`formats-bink` checks a blank 8 by 8 picture and refuses short or ill-formed
bytes. `kingdoms-bink-sweep-data` draws the movies in a Kingdoms installation
and skips when that installation is not set.
