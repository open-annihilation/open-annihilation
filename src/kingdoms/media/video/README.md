# Kingdoms movies

Target `oa-kingdoms-media-video`, header `oa/kingdoms/media/video.hpp`, namespace `oa::kingdoms::media::video`.

Kingdoms plays movies on the menus, at the end of a campaign, and on the load screen. A movie that finishes reports played. A character key or a system key stops it and reports interrupted. Quitting ends it without that result. An unopened movie returns without the interrupted result.

The paths are `intro_movie` (`Movies\intro.bik`), `credits_movie` (`Movies\Credits.bik`), `victory_movie` (`Movies\Victory.bik`), `post_credits_movie` (`Movies\PostTakCredits.bik`), `side_movie_pattern` (`Movies\%s.bik`) and `load_screen_movie` (`Movies\Gui\Loadscreen.bik`) in `video/player.hpp`. A side movie uses the side's name in `side_movie_pattern`. The interface movie is `interface_movie_pieces` pieces, five, of one mebibyte. The shared reader already joins those pieces. This module does not join them again.

A side button opens four menu clips. `video_open_bink_slots` builds each path from the prefix, the decimal indexes 4, 5, 6 and 7, and `.bik`, and opens that clip at the button's left and top. The button holds eight clips; indexes 0 through 3 are left alone. The prefixes the menus pass are `Movies\gui\girl`, `Movies\gui\knight`, `Movies\gui\machine` and `Movies\gui\snort`.

`video_start_side_movie` stores a mission number, reads back the number the load left, adds one when the low byte of its advance argument is not zero, stores that number, and plays the phase movie with argument 1. The mission is the match's mission slot, read again for each of those calls.

`video_shutdown_preamble` runs at the start of display shutdown and changes nothing. `video_shutdown_display` then releases the display, frees the file search held with the colour tables, releases shade, alpha, light, gray and blue when their flag bits are set, and restores the saved mouse-trail count. The flag bits and the table pointers stay as they were. A call that has not been provided ends the program and names the call.

Five routines have no body yet. Routines that are not named yet are not declared. `not_implemented_routines()` returns the five names. `not_implemented` prints `not implemented:` and the name, then ends the program.

`kingdoms-media-video` prints the five names and checks that a call ends the program and names the routine. `kingdoms-media-video-show` checks the four menu-clip paths, the mission number read back before the side movie, the colour-table release order, and that a missing call ends the program and names it. `kingdoms-media-video-data` skips when the installation is absent. Against the installation it checks that `intro_movie`, `credits_movie`, `victory_movie`, `post_credits_movie` and `load_screen_movie` each name a file, compared without regard to case; that `side_movie_pattern`, filled with each side name the installation has a movie for, names a file; and that exactly `interface_movie_pieces` numbered interface-movie files exist, from 1.
