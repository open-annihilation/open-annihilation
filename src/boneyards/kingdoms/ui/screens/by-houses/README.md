# War Room houses

A Crusades house is a band of players with a leader. These screens show the player's house and what its leader can do with the members, or tell a player in no house how to join one.

Target `oa-boneyards-kingdoms-ui-screens-by-houses`, header `oa/boneyards/kingdoms_ui_screens_by_houses.hpp`, namespace `oa::boneyards::kingdoms_ui_screens_by_houses`.

## What the player sees

- The houses button of the Crusades' war room asks for the player's own profile. A member gets their house's console, of honour or of terror by their side. A player in no house, or waiting for one, reads how to join. A profile that says nothing of houses opens nothing.
- The console has four pages. Overview shows the house's text and its achievements. Members lists the leader, the champion and everybody else, the player's own row first in each. Online and Pending list those who are in the Boneyards and those who wait to be taken in.
- A click on a member, or the arrow keys, shows their profile beside the list. Another member can be chosen once that profile has come. The member the player follows has a darker row.
- A right click on a member opens a menu at the pointer: the profile, and for the leader making them the champion, booting them, or accepting and rejecting those who wait. Every action is asked first. When the server has carried it out the members are asked for again, and when it has not the player is told.
- The button under the list boots the member chosen on Members. On Pending it opens a dialogue that accepts or rejects everyone who waits, with one request for each.
- War Room goes back to the Crusades' war room, the map button to the map of Darien, and the way out leaves the War Room.

## Parts

- `src/house_dialogues.cpp`: `HouseDialogues`, the dialogues the game's [multiplayer screens](../../../../../kingdoms/ui/screens/multiplayer/README.md) show for `byhouseconsole_honor`, `byhouseconsole_terror`, `byhousenonmember`, `byacceptorrejectalldialogue`, `rc2line` and `rc3line`. The page beside the list is the [profile page](../by-profile/README.md) laid out for this console.
- `src/houses.cpp`: how the server's answers are read, and the words of each action.

The screens ask the shared service through `house_info_req` and `set_house_member_info`, and the War Room session gives `take` the server's answers. The [war room](../by-war/README.md) asks with `invite_question` and sends with `invite` when a member invites another player into the house. The multiplayer screens load the panels, draw the lists, and route the pointer and the keys.

## Tests

- `boneyards-kingdoms-ui-screens-by-houses`: the member list against recorded answers, and the words of each action.
- The screens themselves are tested with [the War Room session](../../../warroom/README.md).

## Known limitations

- Creating a house, changing its orders, leaving it, paging it or a member, the news and the help say that they are not in this build, or do nothing where the installed game does nothing either.
- The game's files have no page for the overview and the achievements, so both show the text of a page still to come.
