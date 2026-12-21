# The Darien Crusades' meta console

The Crusades' own console: the painted territory map with the selected territory's standing, the way into its war room, and the box that asks before leaving. [The War Room session](../../../warroom/README.md) opens it when the player presses the Crusades button of the [War Room console](../by-war/README.md), and passes it the territory map the [Crusades module](../../../crusades/README.md) holds.

Target `oa-boneyards-kingdoms-ui-screens-by-meta`, header `oa/boneyards/kingdoms_ui_screens_by_meta.hpp`, namespace `oa::boneyards::kingdoms_ui_screens_by_meta`.

## What the player sees

- Opening the console asks to enter the Crusades and tells nothing until the entry is answered. While it is unanswered the console says it is checking the Crusade status, and a refused entry says why. When the entry names another war than the one the player's settings remember, a box says the Crusades have begun anew; the war entered is then remembered.
- The selected territory's name, players in chat, games forming and in progress, map, map type and contest time stand beside the map. The territory selected last is remembered for the next visit.
- Once the entry is answered, a window shows part of the painted map, in its owners' colours, first over the selected territory. A press on the small map moves the window and its frame. A press on a contested territory chooses it and asks for its status; a territory a side holds is not chosen. The first press on each kind tells, once, what it is.
- Overview asks the service for the territory's overview; Territory Details for its history, status and map, and its reconnaissance while no side holds it. News, Help, House Information and the Darien History say that they are not in this build instead of waiting.
- Crusades Room opens the Crusades' war room: the session reopens the [War Room console](../by-war/README.md) on the `bymetawarconsole` panels, whose chat opens with the Crusades' own welcome, with its people, gathering, finder and battles windows. There, making a gathering and House Information are off. Its Crusades button goes back to the meta console.
- Public War Room asks whether to leave the Crusades, unless the player's settings say the box is not shown again; Ok leaves to the public War Room, remembering the tick, and Cancel stays. Exit Boneyards leaves the Boneyards, from the console or its war room.

## Tests

- `boneyards-kingdoms-meta-dialogue`: the meta console and its leave box driven directly: the territory labels and picture, the requests each button asks for, the leave box and its tick, and the status line before and after the entry is answered.
- `boneyards-kingdoms-meta-map-view`: the territory under a press, the window a press on the small map brings, and the small map's pixels, against recorded cases.
- `native-kingdoms-warroom-crusades`: the running game enters the Crusades, moves the window, chooses a territory, opens the war room and leaves; the drawn console changes only its two maps.
- `kingdoms-boneyards-meta-console-data`: the meta console and its war room views on the multiplayer screens with the game's files, driven by a Rover recording through the pointer: a new and a returning player's welcome, a refused entry, the requests sent on entering, asking and leaving, read from the recording, the settings kept in the player's folder, and every control of `bymetaconsole`, `bymetaleave`, the Crusades war console and its people, gathering, finder and battles windows.

## Known limitations

- The overview and territory details pages, the house console, the news and help consoles and the Darien History movie are not in this build.
- The window does not move when the pointer is at the screen's edge or by the arrow keys, a double click on a territory does not open its details, and the secondary button opens no menu. The selected territory does not flash.
