# Media

The movies both games play: the intro player (`oa-media-intro-player`, and
`oa-media-intro-player-null` where SDL3 is missing) and movie playback
(`oa-media-movie-surface`). The director, which makes videos of recorded games,
is Total Annihilation's: [src/totala/media/director](../totala/media/director/README.md).

## Intro player

Target `oa-media-intro-player`, header `oa/media/intro_player.hpp`. It plays
the game's Smacker movies (`Data/1.zrb` to `Data/5.zrb`) for the frontend and
the campaign: `IntroPlayer::open` reads a movie's header, tables and Huffman
trees through `oa-formats-smacker`, and `play` reads one frame at a time
from the file, decodes it with the engine's Smacker decoder, turns the palette
indices into RGB and shows it through SDL3, with the first audio track's
samples queued on a stream of the sound output (`oa/audio/sound_output.hpp`).
It needs SDL3 and nothing else; where SDL3 is missing,
`oa-media-intro-player-null` checks each movie and skips it with one logged
line.

- **Timing.** Frame n is shown n frame periods after the first frame, the
  period being the header's frame-rate field (a negative value counts
  1/100000 s, a positive one milliseconds), in whole nanoseconds.
- **Sound.** `play` starts the sound output for the movie and stops it
  after, so each start has its stop. When the output cannot start (a
  computer with no sound device) or will not take the movie's stream, one
  line is logged and the movie is shown without sound. Full playback then
  waits for the queued samples to play out, for at most 5 s: a sound device
  that stops taking samples ends the movie with an error instead of holding
  the game.
- **Scaling.** Frames are centred on the 640x480 canvas and the canvas is
  letterboxed to fill the window (`letterbox_dest`). Height modes 2 and 4
  double the shown height; in mode 2 the odd rows repeat the decoded row on
  screen and take palette colour 0 in a snapshot.
- **Skipping.** A key that types a character (Escape, Enter and Space among
  them), a quit event, closing the window, a mouse press, a touch or a
  gamepad's A, B or Start (Menu on the Steam Deck) ends the movie as skipped
  (`skips_movie`). The arrows and function keys do not. Every gamepad is
  open while a movie plays, since SDL sends only an open gamepad's buttons.
  Which keys type a character is `types_a_character`
  (`oa/media/movie_keys.hpp`), which Kingdoms' films ask too.
  Other window events go to `PlaybackHooks`.
- **Memory.** One movie keeps its frame tables, its four Huffman tables,
  one frame of palette indices, one RGB frame (and a doubled one in height
  mode 2), the largest frame payload and one audio chunk's samples: at most
  about 2.5 MB for the game's movies. Nothing holds a whole movie.

`intro-player` plays the small movie of
`src/formats/smacker/tests/support/smacker_test_movie.hpp` headless (the
information it reports, three frames, six samples, a snapshot checked pixel
by pixel, a frame limit, the audio and pixel bounds, a damaged frame),
through SDL with the dummy drivers, and on sound outputs of its own: one
that cannot start, one that refuses the stream and one whose device stops
taking samples, where playback ends within its bound. Each movie file is
removed once its players are destroyed, which Windows allows only when they
have closed it. `intro-player-null` checks the player without SDL3.

## Movie playback

Target `oa-media-movie-surface`, header `oa/media/movie_surface.hpp`,
namespace `oa::media::movie` (the declarations are `oa::media::playback`;
`movie` names that namespace). It plays one movie: open, a loop that draws
a frame when the next one is due, and close. The caller supplies the
playback record, the frame it draws into, and the choices that differ
between games. Every routine here has a body.

The playback record carries the decoder, the stopped word, the last full
frame and the device-ownership word. Those members may sit at any offset,
and the record may be any size. The frame carries the pixel bytes and the
row stride, again at any offset, so an 8-bit frame and a wider frame are
the same call.

`MoviePolicy` holds the rest, and the caller fills it. The canvas is what
the picture is centred in; a zero width leaves the picture at the left, and
a zero height leaves it at the top. The caller says whether a frame palette
is copied, whether a window without focus skips the frame, which input
events stop playback and what each one reports, and the flags passed to the
decoder when the movie opens. When the caller checks focus, that question
is asked before the stopped word, including when the movie has already
stopped. One end keeps drawing until the frame routine sets the stopped
word, which it does on the caller's last frame, after that frame has been
drawn. The other end stops when the frame number reaches the frame count,
before that frame is drawn, so a movie of one frame draws nothing. A caller
that wants a pause when the frame is not due supplies the hook; otherwise
the loop polls again.

Two more choices cover how playback ends. `end_result` is what the loop
reports when it reaches its end and no stop key gave a result; it is 0
unless the caller sets it. A stop key marked `clears_screen` runs the
caller's `clear_screen` routine first, and when no pass has yet found the
input queue empty it then waits for the frame and draws it, so a movie
skipped at once still shows one picture.

The decoder is the caller's as well. This library does not open a window and
does not link a game's presenter. Showing the palette and clearing the frame
are the caller's. `movie_pixel_format` maps a display's channel masks to the
decoder's colour-remap flags. `copy_frame_palette` and `read_system_palette`
write a palette of the caller's size and layout: the colours may have any
stride, and the caller says how many are reserved at each end.

`movie-surface` plays a scripted movie on a record whose members and row
stride sit elsewhere, with its own canvas, end rule, end result, keys,
screen clear and open flags,
and on a palette whose colours are wider than a byte. It links no
presenter. Total Annihilation's movie, its record, presenter, palette size
and eight entry points, is `oa-present-movie` in `src/totala/present`
(`tools/layout/tiers.txt` row `src/totala/present totala`). This module is
shared, so that presenter stays with its game.
