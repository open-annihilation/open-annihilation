# Music played in Kingdoms menus and battles

Target `oa-kingdoms-audio-music`, header `oa/kingdoms/audio/music.hpp`, namespace `oa::kingdoms::audio::music`.

This library declares no routine. The shared music reader decodes a compressed track. This library does not play one. The music options page, which loads `MusicOptions.gui` and binds MusicVolume, MusicOn and MusicVolumeVal, belongs to the front end.

One unit, `include/oa/kingdoms/audio/music/routines.hpp` and `src/music-01.cpp`. One routine in this group reads the definition-text cursor. The shared reader already returns that section, and the call takes the document alone. A null cursor means the root.

Three other routines each return one field of whatever object they are given. They are not routines of this library. The window's count of states is read by the interface, not here.

`not_implemented_routines()` is empty. `not_implemented` prints `not implemented:` and the name, then ends the program.

`kingdoms-audio-music` prints how many routines have no body yet, checks that the list is empty, checks that the shared cursor takes only the document, and checks that a call ends the program and names what was called.
