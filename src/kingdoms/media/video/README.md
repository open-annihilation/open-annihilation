# Kingdoms movies

Target `oa-kingdoms-media-video`, header `oa/kingdoms/media/video.hpp`, namespace `oa::kingdoms::media::video`.

Kingdoms plays movies on the menus, at the end of a campaign, and on the load screen. A movie that finishes reports played. A character key or a system key stops it and reports interrupted. Quitting ends it without that result. An unopened movie returns without the interrupted result.

The paths are `intro_movie` (`Movies\intro.bik`), `credits_movie` (`Movies\Credits.bik`), `victory_movie` (`Movies\Victory.bik`), `post_credits_movie` (`Movies\PostTakCredits.bik`), `side_movie_pattern` (`Movies\%s.bik`) and `load_screen_movie` (`Movies\Gui\Loadscreen.bik`) in `video/player.hpp`. A side movie uses the side's name in `side_movie_pattern`. The interface movie is `interface_movie_pieces` pieces, five, of one mebibyte. The shared reader already joins those pieces. This module does not join them again.

Seven routines are named in `video/player.hpp` and have no body yet. Routines that are not named yet are not declared. `not_implemented_routines()` returns the seven names. `not_implemented` prints `not implemented:` and the name, then ends the program.

`kingdoms-media-video` prints the seven names and checks the paths, the piece count, the one-mebibyte piece length, and the played and interrupted results. It also checks that a call ends the program and names the routine.
