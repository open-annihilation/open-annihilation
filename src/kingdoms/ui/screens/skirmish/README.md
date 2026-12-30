# Kingdoms skirmish setup screens

Play the Machine opens the installed battle room. Previous remembers
the map, the two starting sides and the favourite unit limit. Play
checks the map's starting places, local seat, opponent and alliances.
Editing a seat clears readiness. The roster counts assigned players,
including watchers when checking teams. Only active players count
towards map capacity and the minimum of two participants. The
application receives the map, seats, total player count and rules
together and prepares the terrain, unit definitions and unit pool. Play
places commanders at the map starts and runs the battle clock. Escape
returns to setup. Restart uses the same edited room. A battle loaded from a save
restarts from a `Battle` of its own, which `seat_players` fills with the saved players.

A battle returns to the room it was started from. `Setup::start_battle` notes the
list's first visible map as the battle starts, and the next room opened over the
same `Battle` keeps its seats, rules and list position instead of seating one
human and one computer. The computers have other names in every room that opens.
`Battle::seed` starts their shuffle, and the application sets it from the clock
when someone plays in a window.

`Setup::set_pack_maps` supplies both lists with installed pack names and
captions. The room sends the qualified name and shows the map title, size
and player count. The normal preview reader draws the selected pack map
while the application mounts it. A map marked blocked has a grey row. When
the application names a reason a map cannot be played, Play and the chooser's
OK return `Outcome::refused`, `refusal` gives that reason, and the screen stays
open. A list never opens on a blocked map by itself.

The local list combines maps from the installation and separate packages
by internal name. It lists each name once, in case-insensitive order,
when both the map description and terrain are present. The packages that
came with the game have file names that start with a space, and follow all
other maps, as in a network game's list. A row shows the name the
language files give a map of the archives (`map_caption`). Any other map
shows its file's name with a capital at the start of each word. Package artwork
stays outside the normal search. Up, Down, Home, End, Page Up and Page Down move
the map selection, also after a press on the map list or its bar, unless the
unit limit or another list has the keys. The mouse
wheel also changes the selection over the map list. The host and guest
dialogs keep their own mounted map order.

The application owns a `Battle` and `PlayerProfiles` across visits. Give
these, the live options and the mounted files to `Setup`. Its panel contains the visible
controls in canvas coordinates. The desktop sends pointer presses, moves,
releases, activations and keys to that panel. The room and dialog handlers
resolve the sender in the current panel. Each list has its own range,
thumb, page and capture. A press focuses that list or the unit limit for
Page Up, Page Down and the arrow keys until focus changes; in the map list
they always choose a map. Rows reaching
the lower edge stay hidden. Drawing, highlighting and clicks use the
same row positions. The description list uses the row template's font,
width and height.

A click on a seat's colour takes the next colour no other seat has. A
click on its team or side takes the next one. The pointer stays where it
was pressed. The Units slider runs from 20 to `Battle::unit_ceiling`, which
the application sets to the unit limit in Settings, 1500 by default. Its
arrows move it by one. The match allows the number it shows.

`Preview` reads the selected map's description, starting places and
overview, and draws the overview in the kingdom's colours. A page copies
that stored picture from the top left, one sample for one, and leaves colour
index 9 and whatever the picture does not cover as the page's clear sample.
The room draws it in `SelectedMapView`, and the two map dialogs in `MapView`.
The network room's Map and View Map open these same dialogs: the application
opens a `Setup` on that page over its room.

`room_controls.hpp` holds what the battle rooms have in common. `seat_row` finds
a player's row and `show_seat` fills it; `show_rules` shows the settings beside
the rows and says where the Units slider stands; `rule_ticked` and `change_rule`
read and turn the setting a check box stands for. The skirmish room, the network
room and the War Room's battle room all show and change them here.

* Options opens the game's [Options screen](../options/README.md). When the
  installation has no such screen, `Setup` opens a copy of the running
  application's settings with the checkboxes of the Interface, Music, Sound
  and Visual pages. OK applies them to the mixer and to the settings used by
  Play and Restart. Cancel discards the copy.
* Load Game asks the application for the shared saved-game chooser in
  skirmish mode. It uses the active profile and delivers a validated
  selection to the session receiver. With no saved games it
  says so in the game's own message box. Dismissing either dialog preserves the roster, map
  and rules. The application resumes the battle.
* The multiplayer room supplies Map for the host and View Map for a guest.
  A double click accepts a choice. Cancel restores the previous map.
  The application handles live network sessions separately.
* Change User opens the player dialog over the Book of Darien. Player
  names are folders under the Kingdoms save directory. The current name
  lasts for the session. A confirmed deletion moves the folder under a
  hidden numbered directory that keeps its saved games intact, by the rules the
  campaign's name box uses ([player folders](../../frontend/README.md)).

The headless input file accepts `battlemenusingle`, `battlemenumulti`,
`bod`, `choosemap`, `viewmap` and `playerdialogue` as its menu. The
last three open with the corresponding caller behind them. `bod` and
`battlemenumulti` opened this way only lead to these dialogs and back. The
real screens are in [campaign](../campaign/README.md) and
[multiplayer](../multiplayer/README.md).

The skirmish tests cover the installed controls, the roster, paging and
dragging, the saved-game bank and dialog results. The native menu check
drives the application from the main menu through setup to a live match
and exercises the map and campaign dialogs. The headless setup snapshot
shows the composed panel before the window pointer is drawn. The native
check compares both complete map dialogs including the dimmed host or
guest room, and the interior of the host dialog separately.
`native-kingdoms-battle-room` presses every control of the room that Play
the Machine opens, reads the colours, teams, map and unit limit from the
match Play starts, and compares the overview a host and a guest see.
