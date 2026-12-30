# Minimap movie

Draws a movie of a match's minimap and the track of the same frames, for
[`--minimap-movie` and `--minimap-track`](../../../../docs/command-line.md#--minimap-movie-and---minimap-track):
the map's minimap picture, a dot for every unit in its player's colour, a
flash where a unit dies and a cross where a building was lost, and a strip
with the match's time, its tick and each player's live units. The frames
go to the APNG writer ([`src/formats/apng`](../../../formats/apng/README.md)).

Target `oa-present-minimap-movie`, header `oa/present/minimap_movie.hpp`,
namespace `oa::present::minimap_movie`.

## Entry points

- `picture_from_minimap` takes the part of a map's minimap buffer that is
  the map, as the game's minimap reads it: from the top-left, the map's
  shape fitted to the buffer's shorter side. `picture_from_tiles` draws a
  map with no minimap from its tiles, its longer side 252 pixels.
- `Movie::begin` starts a movie from a `Start`: the settings (speed in
  hundredths of real time, frames a second, scale, and whether pictures are
  drawn or the track only), the match palette, the picture, the map's size
  in world pixels, each player's dot colour and the players the strip
  lists.
- `Movie::note_death` notes a unit's death while its record still holds its
  place, owner and type; the app calls it from the match's `unit_died`
  event.
- `Movie::observe` takes every frame due by the world's tick. Frame `n` is
  due `n` × 30 × speed ÷ (100 × frames a second) ticks after the first.
- `Movie::end` takes a last frame at the match's last tick, lets its
  flashes play out, and holds the last frame for 3 seconds. `Movie::write`
  hands back the APNG file, and `Movie::take_track` the track's new lines.
- `mark_of`, `mark_letter` and `minimap_place` say how a unit is drawn and
  where.

## State

A `Movie` reads the world it is handed and never writes it. It keeps the
background (the picture scaled, over the strip), the canvas of the last
frame, the deaths still flashing, the schedule, the writer's frames and
the track's lines not yet handed over. The palette is the match's; the
flash, strip and text colours are its entries nearest white, yellow,
orange, red, dark red, black and greys.

## Invariants

- The kept index the writer stores unchanged pixels as is an entry no frame
  draws: the highest entry neither the background nor any drawn colour
  uses. When the map uses every other entry, its least used one that no
  mark draws is drawn as its nearest other colour, which frees it.
- A unit is a building when its type does not move (`max_velocity` 0), a
  commander when its type has the commander ability, an aircraft when it
  can fly. Its place is its x, and its z less half its height, in whole
  world pixels, as the game's minimap places it.
- A death shows from the first frame due at or after its tick. Buildings,
  then units that move, then commanders are drawn, then the flashes, so
  what moves shows over what stands.
- A tick that went back, or forward by more than two seconds of movie,
  takes the next frame at once and the schedule goes on from it.
- Past 512 MiB of deflated frames no frame is drawn; the track goes on.

## Tests

`present-minimap-movie` checks the picture taken from a minimap and drawn
from tiles, the frame schedule, a dot that follows its unit, a commander's
edge, a death's white disc and yellow ring, a lost building's cross, the
clock in the strip, the kept index freed from a map that uses every entry,
the flashes played out at the end, a jump back and forward, a track-only
movie, the refusals, and the track's lines. The native check
`native-minimap-movie` (`tools/check_native_minimap_movie.py`) plays a brain
match, its replay and a loaded game with and without a movie and checks
they are unchanged, and that the movie shows a commander's walk and its
death where the track places them.

## Limitations

The movie shows every unit, as a watcher with full sight would, and draws
no shots, features or sight. Text in the strip is digits, `:` and `T`.
