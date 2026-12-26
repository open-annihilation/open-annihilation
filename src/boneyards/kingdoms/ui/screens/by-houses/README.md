# War Room houses

A Crusades house is a band of players with a leader. These screens show the player's house and what its leader can do with the members, or tell a player in no house how to join one and let them create their own.

Target `oa-boneyards-kingdoms-ui-screens-by-houses`, header `oa/boneyards/kingdoms_ui_screens_by_houses.hpp`, namespace `oa::boneyards::kingdoms_ui_screens_by_houses`.

## What the player sees

- The houses button of the Crusades' war room asks for the player's own profile. A member gets their house's console, of honour or of terror by their side. A player in no house reads how to join. A profile that says nothing of houses opens nothing.
- A player a house has invited is asked for the answer in the dialogue that tells how to join, with the house's crest: Join the House, Decline or Answer Later. Answer Later is chosen first and sends nothing, and the houses button asks again. The dialogue opens by itself on the War Room's consoles, when the invitation comes and after a login. On the map of Darien and in a battle it waits for the player to come back.
- The first invitation waits for the player's rank. From the fourth rank on, Create a House is also available. The player is warned that founding a house ends the invitation.
- The console has four pages. Overview shows the house's text and its achievements. Members lists the leader, the champion and everybody else, the player's own row first in each. Online and Pending list those who are in the Boneyards and those who wait to be taken in.
- The first row reads Overview until the house's name arrives. The two rows open `TAK_HouseO.htm` and `TAK_HouseA.htm` from `Boneyards/Profile`. If a file is missing, the first page shows the creed, orders, description and contact information the service provides. The second shows each achievement in order. A missing page waits until it has text to show.
- A click on a member, or the arrow keys, shows their profile beside the list. Another member can be chosen once that profile has come. The member the player follows has a darker row.
- A right click on a member opens a menu at the pointer: the profile, and for the leader making them the leader or the champion, booting them, or rejecting those who wait. Every action is asked first. When the server has carried it out the members are asked for again, and when it has not the player is told.
- The player's own row has a line that leaves the house, and so does the button on Overview for a member who does not lead it. The question names the house. It tells a leader who leads it next, or that the house is disbanded when nobody else is in it.
- For the leader the button under the list boots the member chosen on Members. On Pending it rejects everyone who waits, after a question, with one request for each.
- On Overview the leader's button opens two dialogues for the house's texts: its creed and orders of the day, then its description and how to reach it. Ok sends what the first holds and goes on to the second, and the console asks for the texts again.
- A player of the fourth rank or above in no house can create one. The crest dialogue has a slider for the icon, its colour, the shield and the shield's two colours, and shows five shields. A press on a shield brings it to the middle, and the two arrows beside them move one step. A locked part stays, and its slider is grey. Find Closest Match asks the server for a default crest and clears the locks. Ok can be pressed once the house has a name, and the player is told when the name or the crest is taken.
- The new house is of the player's own side. A player who has chosen none is [asked for it](../by-profile/README.md) before the crest opens, and Cancel leaves them without a house. The installed game asks nothing and founds a house of terror. Its two dialogues of texts follow, where Cancel goes back a dialogue, and then its console opens.
- War Room goes back to the Crusades' war room, the map button to the map of Darien, and the way out leaves the War Room.

## Parts

- `src/house_dialogues.cpp`: `HouseDialogues`, the dialogues the game's [multiplayer screens](../../../../../kingdoms/ui/screens/multiplayer/README.md) show for `byhouseconsole_honor`, `byhouseconsole_terror`, `byhousenonmember`, `byhcrestdialogue`, `byhcreate1dialogue`, `byhcreate2dialogue`, `rc2line`, `rc3line` and `rc4line`. The page beside the list is the [profile page](../by-profile/README.md) laid out for this console.
- `src/houses.cpp`: how the server's answers are read, and the words of each action.
- `src/crest.cpp`: the number a crest is sent as, and what each shield shows. The [Crusades](../../../crusades/README.md) paint the crests, and the War Room session hands over their pictures with `set_crests`.

The screens ask the shared service through `house_info_req`, `set_house_member_info`, `find_house_default_crest`, `create_house` and `set_house_info`, and the War Room session gives `take` the server's answers. The [war room](../by-war/README.md) asks with `invite_question` and sends with `invite` when a member invites another player into the house. The multiplayer screens load the panels, draw the lists, and route the pointer and the keys.

## Tests

- `boneyards-kingdoms-ui-screens-by-houses`: the member list against recorded answers, and the words of each action.
- `boneyards-kingdoms-ui-screens-by-houses-crest`: the crest's number and the five shields against recorded cases.
- `kingdoms-warroom-houses-data` and `native-kingdoms-houses`: among the rest, a founder without a side is asked for one first, and founds nothing after Cancel or a refusal.
- `native-kingdoms-crest-arrows`: in the running game the arrows of a crest slider go on from the other end, and a locked slider stays grey and does not move.
- The screens themselves are tested with [the War Room session](../../../warroom/README.md).

## Known limitations

- Paging a house or a member says that it is not in this build, or does nothing where the installed game does nothing either.
- The picture behind the middle shield is always the installed one. The installed game picks one of two at random.
- A long text in a dialogue stays on one line of its entry.
