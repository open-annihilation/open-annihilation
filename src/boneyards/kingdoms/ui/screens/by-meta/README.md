# The Darien Crusades' meta console

The Crusades' own console: the painted territory map with the selected territory's standing, the way into its war room, and the box that asks before leaving. [The War Room session](../../../warroom/README.md) opens it when the player presses the Crusades button of the [War Room console](../by-war/README.md), and passes it the territory map the [Crusades module](../../../crusades/README.md) holds.

Target `oa-boneyards-kingdoms-ui-screens-by-meta`, header `oa/boneyards/kingdoms_ui_screens_by_meta.hpp`, namespace `oa::boneyards::kingdoms_ui_screens_by_meta`.

## What the player sees

- Opening the console asks to enter the Crusades. Until the service confirms the entry the console says it is checking the Crusade status, and a refused entry says why. Some services only tell who holds each land and never confirm; the map works all the same. When the player is already logged in, a warning opens over the map. When the entry names another war than the one the player's settings remember, a box says the Crusades have begun anew; the war entered is then remembered.
- The selected territory's name, players in chat, games forming and in progress, map, map type and contest time stand beside the map. The map opens on the territory selected last, and on a first visit on a contested one, the liveliest that is known. When the service tells that a side holds it, the next contested one is selected. Until the owners are known the labels are empty and there is no map. Its numbers are asked for when it is selected and each time the map comes back.
- Once the service tells who holds each land, a window shows part of the painted map, in its owners' colours, first over the selected territory. A press on the small map moves the window and its frame. A press on a contested territory chooses it and asks for its status; a territory a side holds is not chosen. The first press on each kind tells, once, what it is.
- The window also moves while the pointer rests at an edge or in a corner of the screen, faster the longer it stays, and by the arrow keys. It stands still while a box or a menu is in front.
- Fires show active contests. The small map marks up to five of the busiest. Press `~` or backtick to see capture bars, again for strategic points and territory names, and once more to return to fires. The selection stays marked in all three views.
- The selected territory flashes when the map opens, when it is chosen and by Territory Details, and then stays unlit. C brings the window back to it and flashes it. S keeps it lit without a flash, or unlit again; the player's settings remember that.
- Under the labels the capture scale burns: how far Honor (green) or Terror (brown) has come in taking the territory. The first press on the labels or the scale tells, once, what they say.
- A second quick press on a territory opens its details. The secondary button opens its menu: Details for a territory a side holds; Details and Go to Battles for the selected one; Enter Territory, Details and Go to Battles for another contested one. Enter Territory chooses it. Go to Battles opens its war room on the battles.
- Overview opens the [page about the war](../by-misc/README.md) and asks the service for the overview. Territory Details opens the page about a contested territory, also for one a side holds, and asks for its history, status and map, and its reconnaissance while no side holds it. The menu's Details and the second quick press open the page that fits the territory. The answers fill the page, and Okay goes back to the map. News and Help open the [news and the help](../by-nni/README.md) over the map, and the way back brings the window to the selected territory. House Information is off and reads "Houses (Coming Soon)".
- Darien History opens the current war's replay. Ok returns to the same territory even while the first file downloads. If the war has no address, the file has no changes or the first download takes ten seconds, the viewer says no replay is available and stops asking. Playback starts with the first playable file. Moving the slider preserves play or pause. Acknowledging a failed first download returns to the public War Room. If a later file fails, the film so far stays available.
- Crusades Room opens the war room of the selected territory: the session reopens the [War Room console](../by-war/README.md) on the `bymetawarconsole` panels, in the territory's own chat area, whose chat opens with the Crusades' own welcome, with its people, gathering, finder and battles windows. There, making a gathering is off, and [House Information](../by-houses/README.md) is open to administrators and beta testers. Its Crusades button goes back to the meta console, over the territory whose area the player was in.
- Public War Room asks whether to leave the Crusades, unless the player's settings say the box is not shown again; Ok leaves to the public War Room, remembering the tick, and Cancel stays. Exit Boneyards leaves the Boneyards, from the console or its war room.

## Parts

- `src/meta_console.cpp`: `MetaConsole`, the dialogue the game's multiplayer screens show: the panels, buttons, presses, keys, menus and help boxes.
- `src/map_view.cpp`: the map window and the small map: which territory a press meets, the window's moves, the flash, the tint and the markers.
- `src/capture_scale.cpp`: the scale's flames and its picture.

`MetaConsole::pump` runs the map's clock at thirty ticks a second. The War Room session calls it with each frame.

## Tests

- `native-kingdoms-warroom-crusades-markers` checks the fires, bars, points and names in a recorded war, along with the selection and its flash.
- `boneyards-kingdoms-meta-dialogue`: the meta console and its leave box driven directly: the territory labels and picture, the requests each button asks for, the leave box and its tick, and the status line before and after the entry is answered, and the map of a service that never confirms it. On a made-up map it also checks the clock, the keys, the flash, the presses, the three menus and the capture scale.
- `boneyards-kingdoms-meta-map-view`: the territory under a press, the window a press on the small map brings, the small map's pixels, and the window's moves, flash and tint, against recorded cases.
- `boneyards-kingdoms-meta-capture-scale`: the capture scale and its flames, against recorded cases.
- `native-kingdoms-warroom-crusades`: the running game enters the Crusades, moves the window, chooses a territory, opens the war room and leaves. It opens the three menus and goes to a territory's battles. Overview, Details and a held territory's menu open their pages, which show the service's answers and scroll. The drawn console changes only its maps when the window moves by the small map, an arrow key or the screen's edge, and when the territory flashes or S is pressed. The people of a territory's war room show the pictures of their Crusades ranks. Another run hosts a battle from the Crusades' war room and checks the request. With a slow service the map opens on the first contested territory, and House stays off. History shows different English and French captions for an empty film. Ok returns to the map.
- `kingdoms-boneyards-meta-console-data`: the meta console and its war room views on the multiplayer screens with the game's files, driven by a Rover recording through the pointer: a new and a returning player's welcome, a refused entry, the requests sent on entering, asking and leaving, read from the recording, the settings kept in the player's folder, what a new player is told once, the menus and a territory's war room with its people's rank pictures and battles, a slow service whose map opens on the contested territory with its numbers, a two-file replay with delayed replies, the last change of owner, unavailable replays in all five languages, a late answer after closing or timing out, errors before and after playback starts, and every control of `bymetaconsole`, `bymetaleave`, the Crusades war console and its people, gathering, finder and battles windows.

## Known limitations

- The house console cannot be reached from the map.
