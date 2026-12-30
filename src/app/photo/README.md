# Photo mode

`oa-app-photo` (`oa::app::photo`) is photo mode for every game: the panel on
the Open Annihilation layer and what it chooses, the look over the picture,
and the file a photo becomes. The game keeps the match, the camera, the clock
and the drawing, and hosts this module. How it plays is in
[docs/photo-mode.md](../../../docs/photo-mode.md).

## Entry points

- `photo_visit.hpp`: `PhotoVisit`, everything one visit remembers that is the
  same in every game. A game derives its own state from it.
- `photo_screen.hpp`: `make_photo_screen` makes the panel's screen over a
  `PhotoHost`. Before each layout the screen asks the host for
  `PhotoPanelFacts` and `PhotoChoices`, and each press comes back as one call.
  A fact that says a row is not offered leaves the row out.
- `photo_sizing.hpp`: the sizes, smooth edges and posters. `keep_offered_photo`
  brings a visit's choices to ones that are offered, `grow_photo_mark` and the
  `photo_mark` calls move the area a poster is marked by, and `reduce_photo`
  and `lay_photo_strip` put the picture together.
- `photo_painting.hpp`: `paint_photo_look` and `paint_photo_preview`. The game
  gives the ground's heights for the haze as a `PhotoGround`.
- `photo_saving.hpp`: a photo's name, its record's look, a recording's digest,
  and the sentences the player reads.
- `photo_writer.hpp`: `PhotoWriter` encodes and writes photos on its own
  thread, four at most at a time.
- `photo_clipboard.hpp`: the copy of a saved photo on the system's clipboard.

## Rules

- Nothing here reads a match or changes one.
- A size, a smooth step or a poster that is not offered is never chosen.
- A photo never takes the name of a file, or of a photo still being written.
- The look is painted after the player's gamma and after the guide's crop.
