# Kingdoms campaign, briefing and loading screens

Target `oa-kingdoms-ui-screens-campaign`, header `oa/kingdoms/ui/screens_campaign.hpp`, namespace `oa::kingdoms::ui::screens_campaign`.

Play the Adventure opens the chooser over the Book of Darien. Type a name
or select a player and choose a campaign. The chooser sorts the translated
names of the books in `camps` alphabetically. A book without a translation
keeps its filename, including `.tdf`. The alternate ending belongs to The
Iron Plague. When only Darien is installed, the second row shows that
The Iron Plague is unavailable. Added books remain playable without the
expansion data. The PretendNoExpansion option limits play to Darien.

OK is dark only with nothing typed and no players; with an empty field it
opens the selected player's book. A press on another player writes the name
into the field, with the caret at its end. A press on the player already
selected leaves the field alone, so the field also opens empty when the player
remembered is the list's first. A press on the field leaves the caret where it
was. A letter with no room left is refused, and a narrower one after it may
still fit. A player's name too long for the field loses the letters at its end
there. OK then opens a book for a new player of the shorter name in the
original; here it opens the selected player's.

Click a row to select it. The keyboard stays where it was, so typing
still goes to the name. Pressing a list below its last row or on its scroll
bar, even a grey one, gives that list the keyboard. Tab passes it from the
name to the campaigns, the players and round again. With one campaign it
passes over that list, as the original's box has only the names. The arrow
keys then move the selection. Home and End select the first and last rows.
Dragging the thumb or turning the wheel leaves the selection alone.
After a press on the bar's track, the first press on an arrow moves nothing,
as in the original: the track leaves its hold count behind. A held bar
counts thirty times a second at any frame rate.

## Damaged campaigns

A table that cannot be read shows the original's message, which names the
fault, the section and the file. The original ends after it. Here the chooser
stays open and another book can be chosen. A table without a chapter is refused
with a message too, where the original opens an empty page. A missing mission
opens the book with its title, as in the original. The original ends when Play is
pressed on such a page. Here Play is disabled and the help line says which
file cannot be read.

## Players

A player is a folder that holds `highwater.tak` for the Book of Darien and
`highwaterEXP<book>.tak` for each other book. Players lie in two places: the
folder `BookOptions::saves`, which is the player's own, and `SavedGames` of the
installed game or of the copy the setup made. The files are the original's in
both, so each game reads what the other wrote.

- **The list** holds the players of both places, each name's words with a
  capital, in the order of the alphabet. A name that starts with a full stop is
  left out.
- **Writing** happens in the player's own folder alone. Opening a book makes the
  player's folder there, and a victory writes the progress there. The installed
  game's `SavedGames` is only read.
- **One name in both places** is one player. The file that is further on counts,
  and of two at the same chapter the one that won it. Neither file is changed by
  this: the next victory writes the player's own.
- **Delete** asks in the game's Yes and No box. Yes moves the player's own folder
  to `.removed-N/<name>`, beside the other players. The installed game's folder
  stays. An empty `.removed-N/<name>` remembers that the player of that name
  was deleted, so its installed progress no longer counts. A new player of the
  name starts at chapter one.
- **A name that cannot be a folder**, or that starts with a full stop, opens no
  book. Spaces and full stops at its end are dropped.

The chooser reads FavoriteUser and FavoriteCampaign from GameOptions.
The book limits arrow clicks to earned chapters. Left and Right preview
locked chapters with Play disabled. A new player
starts on chapter one with both arrows disabled. Typing wasabi in the
book unlocks the installed chapters. Change player, open the saved games
dialog or start a chapter.

The book uses `fill_loading` to show the first map stage. As the match loads,
the shared loading dialog updates the captions, progress bars and movie.
The battle opens as soon as it has loaded. After a run of a set number of
ticks the last picture stays in place instead.

F2 from loading previews the paused briefing. F2 again opens the scrolling
Game Information page. Choose Briefing to reopen the page. Escape closes
one dialog at a time. The battle fills its opening page with `fill_briefing`,
from the current game's pause state, mission kind, chapter, localized headings
and orders, and calls `dismiss_briefing` when a key starts the battle. The Game Information owner supplies
its parent and the briefing page to `fill_game_info` for placement in the guide.
The scrolling list keeps the latest 65,535 orders. Its slider is a
separate control and does not count toward the row limit.

Play opens the loading panel. The application then plays the chapter's films,
as for every launch of a chapter, and loads the selected mission when they end
or the player skips them. The battle then waits under its aims for a key.
A victory advances the active book for this player and is kept for the next start.
Load Game opens the player's saved battles from the book or pause menu, those
in the player's own folder and those in the installed game's.
Resuming a battle returns the journal to its saved chapter without unlocking later pages.
A recording player will need to supply the recorded
names and completed percentages, including the eighth row. The Atlas is
an external HTML document with no menu controls.

The `kingdoms-ui-screens-campaign` tests cover the installed controls,
saved chapters, the players of both places, both briefing layouts, campaign
availability and session filtering. `native-kingdoms-players-*` plays the list,
a won chapter over two starts, and Delete by mouse, keys and gamepad. The
`native-kingdoms-players-campaigns` check plays with one, four and forty
books, resumes a saved battle from another book and checks the next chapter
after a victory. The application tests exercise Play the Adventure and check the
pictures before dismissal, including movie playback and loading.
