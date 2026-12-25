# The Kingdoms main menu

Both menus use `oa-kingdoms-ui-screens-mainmenu`. Its headers are
[the menu](include/oa/kingdoms/ui/screens_mainmenu.hpp) and
[the movie display](include/oa/kingdoms/ui/screens_mainmenu/menu_movie.hpp).

The [game runtime](../../../app/README.md) loads the selected menu, draws the
version and routes input through the desktop. The four movie buttons take
a press inside their own rectangles. Options and Exit act on release.
The menu looks up the activated child by name in the desktop store.

| Control | Result |
| --- | --- |
| PlayStory | The Book of Darien, with the intro on the first visit if it has not played |
| PlayComputer | Single-player battle menu |
| PlayPlayer | Opponent selection, or a notice for an incomplete installation |
| Options | The game's Options panel |
| Credits | Credits over the menu |
| Exit | End the game |
| Version and HelpText | Display only |

The runtime opens the selected panels and lets the player return. Adventure
opens the player and book chooser. Play the Machine opens the two-seat
skirmish setup. Settings and Library use the shared menu overlay.
The [movie screens](../movies/README.md) play the logo, story film and Credits
with sound when a window and audio output are available.
The logo leads straight to the menu. A character key skips the movie. Each movie
button opens slots four through seven with the shared video service.
The first move shows the help line. The next frames play the enter,
hover and leave clips over the button, skipping unavailable clips.
Opening the campaign book or starting a battle closes every clip
(`MenuFigures::release`); the next drawing of the uncovered menu opens
them again from the same files.

The menu session keeps the campaign mark and the played flag across visits.
The app hands the flag on when a battle opens the main menu afresh, so the
intro plays once in a run.
It reserves a panel before dispatching its constructor. The app binds the
book at mode zero and keeps the record while the book is open. Opponent
selection, the single-player battle menu, Options and Exit use the frontend
and lobby services. The menu resumes its music stream when playback ends
or is interrupted. The shell handles the shutdown request after dispatch.

`kingdoms-ui-screens-mainmenu` checks the controls, hit boxes, version,
panel close flag and first and later clicks. With game data,
`kingdoms-ui-screens-mainmenu-data` checks the displayed pixels against
the Bink reader for all four figures. `kingdoms-app-data` drives both menus
through their choices and back, ending with Exit.

## Panel and playback ownership

The app's `MenuPanels::open` keeps the reserved `frontend::BookScreen`
in mode zero. The pending refresh belongs to the book, independently of
the menu's cleared story selection. After the story film (or immediately
on a later visit), `MenuPanels::refresh_book` passes that record to
`bod_main_refresh_page`. The first refresh asks for a player, or for a
player and campaign when there are several books. The menu session
survives a return from the chooser. Profile selection and subsequent
chapters belong to the campaign screen.

The app hands the film to `Cinema` once and keeps the menu session alive
until it returns. End, skip, a failed open and shutdown all release the
pause through `finish_movie`. The session's score shuffles the interface
music list before the logo. After the logo, the shared music device plays
one file at a time at the saved volume. The first Adventure
and each visit to Credits suspend that same stream. The session advances
the list when the queued samples run out. A battle replaces the menu
playlist on that player. Muted runs open no device. Headless sound checks
use the dummy driver.
