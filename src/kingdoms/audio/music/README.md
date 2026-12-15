# Music played in Kingdoms menus and battles

Target `oa-kingdoms-audio-music`, header `oa/kingdoms/audio/music.hpp`, namespace `oa::kingdoms::audio::music`.

This library chooses tracks and controls playback. The shared music reader decodes the compressed audio. The music options page, which loads `MusicOptions.gui` and binds MusicVolume, MusicOn and MusicVolumeVal, belongs to the front end.

The first unit uses `include/oa/kingdoms/audio/music/routines.hpp` and `src/music-01.cpp`. One routine in this group reads the definition-text cursor. The shared reader already returns that section, and the call takes the document alone. A null cursor means the root.

Three other routines each return one field of whatever object they are given. They are not routines of this library. The window's count of states is read by the interface, not here.

`not_implemented_routines()` is empty. `not_implemented` prints `not implemented:` and the name, then ends the program.

`kingdoms-audio-music` prints how many routines have no body yet, checks that the list is empty, checks that the shared cursor takes only the document, and checks that a call ends the program and names what was called.

## Tracks and playback

The second unit in `music/tracks.hpp` and `src/music-02.cpp` implements
18 routines. `MusicPlayer` is the match sound device (`sound::WaveDevice`).

* `music_load_track` publishes the active player, counts wave files with
  `music_query_player`, sets the initial level to 64 and enables playback.
  The shared asset store counts matches for the current variant of
  `Music\*.WAV`.
* `music_load_interface_tracks` uses the shared definition reader. The
  caller supplies the 32-byte menu list. It holds at most 31 numbers
  followed by zero. Missing files and sections leave the list alone.
* `music_shuffle_numbers` and `music_shuffle_track_list` shuffle numbers
  and file names respectively. Both draw again for a spent slot using
  the caller's random state. A null number list clears only the count.
  An empty number list also selects numbered playback and writes a zero.
* `music_open_track` reads a console command. `music_select_track` builds
  the numbered path. `music_open_stream` replaces the current stream
  without disarming playback. `music_stop_stream` calls
  `music_close_stream`, which disarms playback when closing a live stream.
* `music_start_track` checks the preference and `music_stream_status`,
  calls `music_set_enabled` and `music_set_volume`, sets the wave level
  through the shared mixer and pumps the player. `music_pause_stream`
  resolves the match player if present. `music_set_paused` requires an
  enabled device, an open stream and active playback.
* `music_set_mode` stops on zero. In mode 1, `music_pump_stream` tries
  the next number before wrapping the index. In mode 2 it advances
  within the shuffled list and selects a number or opens a path.
  Stream completion pumps the currently active player.

The owner supplies variant paths, archive access and console tokens.
It keeps `PlaybackHooks` with the active reference, resolves the match
device and binds stream I/O. The host passes the current bindings to
the completion callback. A missing operation ends the program when
needed. `kingdoms-audio-music-tracks` checks both lists, random state,
file lookups, player bytes and device calls without opening a sound device.
