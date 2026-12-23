# Kingdoms movies

Target `oa-kingdoms-media-video`, header `oa/kingdoms/media/video.hpp`, namespace `oa::kingdoms::media::video`.

Kingdoms plays movies on the menus, at the end of a campaign, and on the load screen. A movie that finishes reports played. A character key or a system key stops it and reports interrupted. Quitting ends it without that result. An unopened movie returns without the interrupted result.

The paths are `intro_movie` (`Movies\intro.bik`), `credits_movie` (`Movies\Credits.bik`), `victory_movie` (`Movies\Victory.bik`), `post_credits_movie` (`Movies\PostTakCredits.bik`), `side_movie_pattern` (`Movies\%s.bik`) and `load_screen_movie` (`Movies\Gui\Loadscreen.bik`) in `video/player.hpp`. A side movie uses the side's name in `side_movie_pattern`. The interface movie is `interface_movie_pieces` pieces, five, of one mebibyte. The shared reader already joins those pieces. This module does not join them again.

A side button opens four menu clips. `video_open_bink_slots` builds each path from the prefix, the decimal indexes 4, 5, 6 and 7, and `.bik`, and opens that clip at the button's left and top. Each open calls `video_open_bink_clip` with the corresponding entry in the button owner's storage array and the decoder and display services in `MenuClipHooks`. The button holds eight clips; indexes 0 through 3 are left alone. The prefixes the menus pass are `Movies\gui\girl`, `Movies\gui\knight`, `Movies\gui\machine` and `Movies\gui\snort`.

`video_start_side_movie` selects the mission number on the end-of-mission button, reads back the number the load left, adds one when the low byte of its advance argument is not zero, stores that number, and calls `video_play_named_movie` for phase one with the supplied campaign services. The mission is the match's mission slot, read again for each of those calls.

`video_shutdown_preamble` runs at the start of display shutdown and changes nothing. `video_shutdown_display` releases the display, then the file search. The file service clears the search reference. The shared table routine hands the flagged shade, alpha, light, gray and blue references to their owner in that order, including a null reference when flagged. The flags and table references stay in place. Mouse trails are restored last.

`video_open_bink_miles` prepares the player and selects its sound output. `video_open_bink_clip` opens a menu movie in memory at its saved position, allocates its 16-bit picture and decodes frame one. `video_bink_frame_count` and `video_bink_frame_number` return zero for a closed movie. The frame number starts at one. `video_close_bink_clip` releases the decoder, surface and picture in order.

`video_present_bink_frame` waits for a frame, reuses a decoded picture when requested, draws it and advances. A whole surface uses 5-5-5 colour. Without one, the 5-6-5 picture is drawn whole from the clip's pixels at the clip origin. The module cuts no picture into tiles: the display splits a picture into as many textures as its card needs (`oa::app::TiledTexture`). The owner supplies one `MovieStorage` per player or menu slot and binds the decoder, sound output and display through `ClipMovieHooks`.

`video_play_named_movie` plays the side movie on entry to campaign phase one. Interrupting it skips the mission's second movie. A failed open still allows the second movie.

`video_play_bink` is the shared movie loop (`oa::media::movie::play_movie`), run by the movie screens with Kingdoms' choices: playback reports played at its end, and a character key clears the screen and, before the first idle pass, shows one last picture. One full-screen service remains pending. `video_play_metagame_movie` joins five files without checking their headers or lengths. The shared reader validates both before joining them. `not_implemented_routines()` returns that name. `not_implemented` prints `not implemented:` and the name, then ends the program.

`kingdoms-media-video` checks clip lifetime, frame timing, picture contents, drawing order, campaign paths, the shared playback and file rules, and the diagnostic for an absent service. `kingdoms-media-video-show` checks the four menu-clip paths, the mission number read back before the side movie, the advance byte and wraparound, display shutdown order, table ownership and mouse trails. A missing service ends the program and names the service. `kingdoms-media-video-data` skips when the installation is absent. Against the installation it checks that `intro_movie`, `credits_movie`, `victory_movie`, `post_credits_movie` and `load_screen_movie` each name a file, compared without regard to case; that `side_movie_pattern`, filled with each side name the installation has a movie for, names a file; and that exactly `interface_movie_pieces` numbered interface-movie files exist, from 1.

## Display and movie lifetime

The frontend target `oa-kingdoms-ui-frontend-movie` supplies
`video_alloc_movie_player` in `oa/kingdoms/ui/frontend/movie_player.hpp`.
It gives the match a reference into the renderer's
`ImageBuffers`. It calls `ui_init_movie_player` with the resolved audio driver
and frontend sound services. The match owner stores the returned reference
in its movie player slot and keeps the pixels in the same store.
Closing releases the movie, the renderer surface under lock,
then the pixels. Freeing the player leaves the match slot alone.

`video_reset_view_640x480` sets the inclusive clip and the default palette
scale. `video_init_display` selects the display, saves and disables mouse
trails, configures input and file search, and allocates the selected colour
tables. At shutdown, `DisplayOwner` supplies the active display, queue store,
lock and cursor services. The active display releases its worker and images
before the settings lose their file search and tables. The platform owns the
worker and its event. Keep its hooks, display and lock alive until it stops.
The worker acknowledges shutdown by clearing the stop request. After twenty
100 ms waits, release continues even without acknowledgement.

`video_set_time_scale` resets ten countdown slots. A tick takes two samples,
using the second as the next starting point. Each expired action runs once
and can change its period before the reload. Frame rate uses unscaled
milliseconds and publishes only after the window exceeds one second.

`kingdoms-media-video-display` checks player lifetime, table ownership,
cursor contention and timeout, clock wraparound and frame window boundaries
without starting a worker or opening a window.
