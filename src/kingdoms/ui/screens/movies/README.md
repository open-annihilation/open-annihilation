# Kingdoms movie screens

The library `oa-kingdoms-ui-screens-movies` provides
`oa/kingdoms/ui/screens_movies.hpp` in `oa::kingdoms::ui::screens_movies`.
These screens have no controls. Their caller keeps the menu or match alive.

## Cinematics

Give `MovieScreens` the mounted files, the match's idle `KingdomsMoviePlayer`,
a separate software frame and the window's `MovieHooks`. The window polls
input, paces the pictures at the file's frame rate and presents each picture
with its decoded sound tracks. Keep a quit request for the outer event loop.

- Startup passes `logo_movie` to `video_play_bink` after creating the menu
  when the player has not skipped the logo.
- `MovieScreens::video_play_menu_movie` plays Credits with the menu's music
  paused. Music resumes even if the file cannot be opened. The game does not call
  it: the [main menu](../mainmenu/README.md) passes Credits to `video_play_bink`.
- The campaign owner supplies the mounted mission's mode, first seat,
  string slots and sound stream to `video_play_named_movie`. Phase one
  selects the side movie and then slot 7 unless the side movie was skipped.
  The movie service plays each selected path through `video_play_bink`.
- `MovieScreens::video_play_end_movie` plays Victory, Credits and the
  post-credits movie, then closes the results window. Skipping Victory
  omits both later movies. Skipping Credits still plays the last movie. The game
  does not call it: its [result screen](../endgame/README.md) plays the same films.
- `video_play_bink` also plays `first_time_movie`, the film for the first visit.
  The game does not play it. A complete file takes precedence. Otherwise
  `video_play_metagame_movie` joins the five numbered pieces in memory and checks
  their combined length against the header. It returns false and leaves its output
  alone when a piece is missing or invalid. Nothing writes to the game folder.

Playback is the shared movie loop (`oa::media::movie::play_movie`) with
Kingdoms' choices as its policy: the end rule, the played result at the end,
the three stop keys and the screen clear. It streams into a centred 5-5-5
picture. A character or mouse press clears the frame and presents black
before interrupting playback. Before the first idle poll it also shows one
picture. A system key interrupts immediately. Playback ends on reaching the
last frame number, before drawing that frame.

## Loading

Use `LoadMovie::services()` as the movie part of the frontend's `DialogHooks`.
Keep its context while adding the other dialog services. Pass the same hooks
to `ui_build_load_screen`, `ui_present_load_movie_frame` and `ui_close_load_screen`.
The software clip draws at the animated control's origin. Each draw steps the screen and presents the
current picture before seeking to the frame chosen by loading progress.
The decoder reads that one-based number on the next decode. Close releases
the clip resources. A missing movie leaves the rest of the screen running.

## Coverage

`kingdoms-ui-screens-movies` checks playback results, placement, input,
campaign endings, the first visit and progress updates.
`kingdoms-ui-screens-movies-data` decodes installed pictures of the six
full-screen films and the loading movie, and plays the intro and a side movie to
the end. Pass `--data --capture DIRECTORY` to the movie test to save picture 60
from each full-screen film. Pass `--capture DIRECTORY` to the application
data test to save the installed loading panel for Abnar's Terrace at
75 percent and the menu after Victory. Each unscaled 640 by 480 frame has a companion file naming
the movie and its zero-based picture index. The panel shows picture 153,
selected on the preceding update at 66 percent.

The full-screen display uses a dedicated 640 by 480 software frame with a
packed 16-bit row for every scan line. This covers the Bink reader's default
size limits, so its locked pixel storage is available for every accepted
movie. A smaller custom canvas rejects an oversized picture before playback.
