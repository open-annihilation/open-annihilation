# Kingdoms load and save screens

The F2 menu opens the installed **Load Game** and **Save Game** dialogs.
Move over Play Computer, press F2, then choose Load Game or Save Game.
A load with no matching files gives the empty-folder notice. At the main menu
F2 opens these dialogs only for an input script with `"battle_menu_preview": true`.
That preview has no running match. It can inspect a saved game and delete
it, and it reports a request to save or resume without starting a match or
writing a save.

Link `oa-kingdoms-ui-screens-loadsave` and include
`oa/kingdoms/ui/screens_loadsave/save_chooser.hpp`. Construct one `Chooser` with the mounted
archives, a `SaveSession` and the activated button name. Pass desktop
messages to `input`. Use `panel` and `radar` to draw the visible controls.
Read `action` and `take_notice` after each message. A notice is for the
game's own message box: over the dialog while it is still open, else over
the screen or battle behind it.

The application makes its own session for a chapter, a skirmish and the skirmish
room, and saves and resumes those battles. A network battle cannot be saved. The
campaign book opens LoadGame directly with its selected player's directory and
campaign mode.

A caller can lend another session via `Launch::saves` for the duration
of `run`. Supply the resolved player directory, mission mode, player name
and an acceptance callback. The mode selects the pause menu. LoadGame and
SaveGame use the same session.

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
acceptance. Choosing another saved game updates the preview and fills the
edit on Save. A press on the chosen one leaves the edit as it is, and the
edit keeps the keys. The rows stay in place when clicked. Pressing the scroll track moves the
list one row toward the pointer, and holding the button goes on, row by row, until the thumb
is under it. The owner calls `Chooser::pulse` thirty times a second for that. Dragging the
thumb scrolls to either end. The mouse wheel leaves the list alone.

On Load the list has the keys. Up, Down, Home and End choose a row, and the list moves only
for a row out of view; Page Up and Page Down show the chosen row first. On Save the edit has
the keys as the dialog opens, and none of these reaches the list. Tab gives the keys to the
list and back. There Home, End, Page Up and Page Down fill the edit with the chosen name, as
in the original game. Up and Down choose a row and leave the edit alone. That differs from the
original game, which fills the edit then too, so that a step in the list never makes Enter save
over another game.

A double click on Load opens the selected bank. A file that is damaged, or
belongs to another kind of battle, is told in the game's box: "The saved
game file is corrupted." As in the original game it ends the battle, the room or the
campaign book it was chosen in, and the box stands over the main menu. The dialog
checks that a skirmish's map is installed. `SaveSession::chapter` checks a chapter's
book and mission.

The edit takes the letters its control has room for, measured with
`SaveSession::text_width`, as many as the original game takes. A narrow letter
can still fit where a wide one did not. Save without a name, or with one that
some system cannot keep as a file, says so in a box, and the edit takes letters
after it. `save_file_name` in `oa/data/saves/save_name.hpp` holds the rule for
both games. A name that a save in the folder has already means that save, also
when only the case of its letters differs.

A saved game's name is its file's name alone: the file holds none. The original
takes only the letters of ASCII. This box takes the letters of any language, and
the original reads such a save under any name its Windows can show, or once the
file is given a plain one.

The saved map covers its control without the last column and row, which show
the dialog's picture, as in the original game.

Files appear newest first. Both screens hide campaign progress files.
Load also lists the saves in `SaveSession::installed`: for chapters the
player's folder in the installed game's `SavedGames`, for skirmishes
`SavedGames` itself. A save of the same name in the player's own folder is
listed instead of it. The installed game's saves are only read: Delete leaves
them and says so, and Save lists and writes the player's own folder alone.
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
  the map's place, the box over a nameless Save and the profile receiver.
- `kingdoms-app-message-boxes-data` types names into
  the edit and reads both refusals of a name in a battle.
- `kingdoms-app-resume-match-data` loads a mission's saved game from a
  skirmish, whose battle goes on.
- `native-kingdoms-loadsave` runs the Linux game headless with a separate
  home for each journey. It opens both dialogs through the F2 menu,
  compares their snapshots and checks acceptance and a corrupt load.
  It also checks which file Delete removes after repeated clicks, a wheel
  turn, track presses and a drag through a list of thirty games.
- `native-kingdoms-players-chapters` and `native-kingdoms-players-skirmishes`
  load the installed game's chapters and skirmishes by clicks.
