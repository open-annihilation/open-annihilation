# War Room player profiles

The War Room's three profile dialogues: viewing a player's profile, editing one's own, and changing the registration's password and e-mail address.

Target `oa-boneyards-kingdoms-ui-screens-by-profile`, header `oa/boneyards/kingdoms_ui_screens_by_profile.hpp`, namespace `oa::boneyards::kingdoms_ui_screens_by_profile`.

## What the player sees

- **A profile** (`byviewprofiledialogue`): the player's name, and the installed page `Boneyards/Profile/Personal_NoName.htm` with visits, time, contact, biography, the Darien Crusades title and rank picture, and the ladder standings. The page shows its own defaults until the server answers. A page that fits hides the slider. Okay, Enter and Escape close it.
- **One's own profile** (`byprofileeditdialogue`): contact line, biography (255 characters each) and whether pages are ignored. Okay sends a change and waits, greyed, for the answer. Without a change it closes and sends nothing. A member of a house who asks for another affiliation is asked to leave the house first.
- **The registration** (`byeditregistrationdialogue`), opened from one's profile: a new password, shown as asterisks, and the e-mail address.
- The answer to a change is read in a message box: "Profile updated successfully." or "Profile could not be updated. Try again later.", and the same for the registration.

## How it fits

- `ProfileDialogues` asks and changes profiles through the shared Boneyards service, `request_profile` and `submit_profile`, the calls Total Annihilation's profile console makes.
- It is a `WarRoomDialogue` ([`war_room_dialogue.hpp`](../../../../../kingdoms/ui/screens/multiplayer/include/oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp)). Kingdoms' multiplayer screens load its panels, pass it input and draw its pictures. The [War Room session](../../../warroom/README.md) owns it and hands it to the game through the extension table's `online_dialogue`.
- The page is drawn by the shared Boneyards markup (`oa-boneyards-html`) with its fields put in first. The page and its pictures are installed as loose files.
- Rank pictures come from `anims/bymetaplayer/BYMetaPlayer.tsf` (Crusades ranks, ten a side) and `anims/png ranks/BYPlayerRankIcons.tsf`.

- `profile_page.hpp` draws a page or a listed picture of the installation for the War Room's other dialogues too.

## Tests

- `boneyards-kingdoms-ui-screens-by-profile`: recorded cases for the ladder fields a page names and the rank picture it chooses, and each dialogue over a recorded Rover session: what it loads, sends and tells the player.
- `kingdoms-ui-screens-by-profile-data`: the installed page against the same page with its fields typed in, at places down its whole length, every Crusades rank picture, and the multiplayer screens over every control of the three dialogues.
- `kingdoms-warroom-profiles-data` plays them in the running game.

## Known limitations

- The [War Room console](../by-war/README.md) opens a person's profile with `view`. The console that calls `edit` is not here yet.
- Choosing another affiliation outside a house opens the houses screens' own dialogue, which is not here yet. The button does nothing then.
