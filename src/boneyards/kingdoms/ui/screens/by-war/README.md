# The War Room console

The first screen of the War Room after the login: the chat of the gathering the player is in, the people there, the chat areas with their gatherings, whispers and pages. [The War Room session](../../../warroom/README.md) opens it when the dossier arrives and passes it what the online client reports.

Target `oa-boneyards-kingdoms-ui-screens-by-war`, header `oa/boneyards/kingdoms_ui_screens_by_war.hpp`, namespace `oa::boneyards::kingdoms_ui_screens_by_war`.

## What the player sees

- The top strip shows tips from the installed game in both war rooms and on the Crusades map. A press asks for a tip or speeds up the one showing. An installation with just the archives has no tips.
- The right button's menus and the refusal of a battle leave the screen at full brightness. A profile still dims the console behind it.
- On entry the console asks for the chat areas and goes to a gathering with fewer than 20 people, the first by name. When every gathering is fuller it takes the emptiest. The way out turns while an answer is awaited.
- People and Gatherings switch the list at the right. An area opens and closes with a click, and a click on a gathering goes there. A gathering that turns the player away brings them back to the last one, which is asked for a frame after the answer: the client loses a request made while it hands an answer over.
- The first line over the people counts the gathering's battles. The first over the gatherings is the server's name. An arrow before an area tells whether it is open. The player's own gathering has a gold band, and the person or gathering whose menu is open a green one.
- A line of the chat that takes several rows has the further ones set in.
- A right click on a gathering opens a menu: its page, entering it, and taking it off the list. Create a Gathering, a gathering's page and its password are [dialogues over the console](../by-gatherings/README.md), as are the locator's search and Quick Play. Locator shows the last search at the right. A right click on the person or the battle found opens a menu of one to three lines: the profile, a page, going to the person's gathering, finding the person's battle, viewing or joining a battle, or the Darien Crusades.
- A right click on a person opens a menu: the profile, which [its own dialogue](../by-profile/README.md) shows over the console, the whisper lock and mute. In the Crusades a member of a house also finds a line that invites a person in no house into it. The question names the person, and the invitation goes out on Ok. `+whisper`, `+page`, `+sortpeoplebyname`, `+sortpeoplebyrank` and `+sortpeoplebytime` are typed. The other commands are those of the shared [chat console](../../../../screens/README.md).
- Over the lists stands the gathering's name in lower case after "War Room: ".
- In the Crusades the console lists the territories' chat areas alone and enters the one it is opened for. A person's picture is that of their rank in the Crusades, ten to a side; a person without a rank has one of the War Room's. By rank, each side counts from its own first picture.
- In the Crusades hosting a battle and going to a gathering need a side. A player without one [chooses it](../by-profile/README.md) first and goes on once the server has taken it, with the password they had typed. A player whose profile has not come yet is not asked: it is asked for again, and they go on when it says they have a side. The gathering the player lands in needs none.
- Whispers are blue, the game's own lines grey and the staff's green. The Crusades show nobody as staff.
- A notice opens the shared box with OK alone, over a console that goes on showing the chat. A page opens a box of its own. With Reply to Page ticked, OK opens the page dialog addressed to its sender. The horn under the people list opens the same dialog for a page by name.
- Chat, names and pages take any language the menu's fonts hold.
- Public Chat in the battle room joins the last gathering for its talk and people. Turning it off leaves the gathering. A watcher reads battle reports in the console chat.
- Battles shows the gathering's battles, which [their own dialogues](../by-battles/README.md) host, join and watch over the console. Going to another gathering leaves the last one and its battles before the next is entered and its battles are listed.
- Quick Play is open to administrators and beta testers. In the Crusades' war room the same button opens the player's [house](../by-houses/README.md), for the same accounts.

## Parts

- `src/war_console.cpp`: `WarConsole`, the dialogue the game's [multiplayer screens](../../../../../kingdoms/ui/screens/multiplayer/README.md) show for the installed screens `bywarconsole`, `bywarpeoplewindow`, `bywargatheringwindow`, `bywarfinderwindow`, `bywarbattleswindow`, `bywarplayerpagedialogue`, `bypagemessagedialogue`, `rc1line`, `rc2line`, `rc3line` and `rc4line`.
- `src/room_tree.cpp`: the areas and gatherings, in the order they are listed, and the choice of the first gathering.
- `src/chat_text.cpp`: what a line says and its colour.

The console says what each screen holds and what its controls do. The multiplayer screens load the panels, fill and draw the lists, and route the pointer, the keys and typed text.

## Tests

- `boneyards-kingdoms-chat-text`: lines and the gathering list by themselves.
- `kingdoms-boneyards-war-console-data`: the console on the multiplayer screens, driven by two Rover recordings through the pointer and the keys. It reads what was sent back from the recording and presses every control. The menu of a person follows recorded cases, and a battle and a gathering wait for the player's side.
- `native-kingdoms-war-console`: the same recording in the game.

## Known limitations

- Go to Server, on the menu of a person who is on another server, says that it is not in this build.
- In the Crusades' war room the names the locator finds have no menu.
- News ticker lines are not shown, and there is no filter for bad language.
