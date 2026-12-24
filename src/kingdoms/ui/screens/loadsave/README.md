# Kingdoms load and save screens

The F2 menu opens the installed **Load Game** and **Save Game** dialogs.
Move over Play Computer, press F2, then choose Load Game or Save Game.
A load with no matching files gives the empty-folder notice. The current
menu preview has no running match. It can inspect a saved game and delete
it, and it reports a request to save or resume without starting a match or
writing a save.

Link `oa-kingdoms-ui-screens-loadsave` and include
`oa/kingdoms/ui/screens_loadsave/save_chooser.hpp`. Construct one `Chooser` with the mounted
archives, a `SaveSession` and the activated button name. Pass desktop
messages to `input`. Use `panel` and `radar` to draw the visible controls.
Read `action` and `notice` before dropping the dialog.

The application can borrow a session via `Launch::saves` for the duration
of `run`. Supply the resolved player directory, mission mode, player name
and an acceptance callback. The mode selects the pause menu. LoadGame and
SaveGame use the same session. The campaign book can open LoadGame directly
with its selected player's directory and campaign mode. The default F2
preview uses the Kingdoms Saves directory and reports each request.

The receiver gets one `SaveRequest` with the absolute or profile-relative
path as supplied by the session, the mode and the operation. A successful
load check also passes the campaign name and unit limit when present. The
owner switches books, applies limits and writes or restores the match.
Cancel returns to the covered menu without a request. A failed load
does not send a request either.

A saved game names its map or mission by file. The dialog shows the title
the interface wording gives that file, or the file's name when it has none.

The chooser binds `MenuHooks::choose_save` and `MenuHooks::fill_names` to
`save_open_saved_games_list` and `fill_saved_game_list` in
`oa/kingdoms/ui/screens_loadsave.hpp`. The [battle menus](../../ingame-menus/README.md)
read the summary and radar and handle selection, deletion, validation and
acceptance. A single click updates the preview and fills the edit on Save.
The rows stay in place when clicked. Pressing the scroll track moves the
list one row toward the pointer. Dragging the thumb scrolls to either end.
The mouse wheel leaves the list alone.
A double click on Load opens the selected bank. A damaged file can return
the player to the main menu. The preview checks skirmish map names. A live
campaign still needs its mission and profile services.

Files appear newest first. Both screens hide campaign progress files.
Each row uses the installed group and label, with the extension hidden.
Rows retain their exact directory entries even when captions coincide.
A changed edit proposes a new filename. An unedited selection keeps its
original spelling.
A refresh retains the selected position up to the end of the remaining
list. A load list containing only progress files closes with a notice.
Deleting the very last file leaves the empty list open.

## Tests

- `kingdoms-ui-screens-loadsave` covers opening, filtering, row layout,
  name validation, preview and load outcomes in memory.
- `kingdoms-ui-screens-loadsave-data` checks the two installed trees and
  drives their controls with a temporary directory of thirty saved games.
- `kingdoms-app-loadsave` checks desktop input, SDL click counts, activation,
  radar drawing and the profile receiver.
- `native-kingdoms-loadsave` runs the Linux game headless with a separate
  home for each journey. It opens both dialogs through the F2 menu,
  compares their snapshots and checks acceptance and a corrupt load.
  It also checks which file Delete removes after repeated clicks, a wheel
  turn, track presses and a drag through a list of thirty games.
