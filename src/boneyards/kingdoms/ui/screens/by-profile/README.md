# War Room player profiles

The War Room's profile dialogues: viewing a player's profile, editing one's own, changing the registration's password and e-mail address, and choosing a side in the Crusades.

Target `oa-boneyards-kingdoms-ui-screens-by-profile`, header `oa/boneyards/kingdoms_ui_screens_by_profile.hpp`, namespace `oa::boneyards::kingdoms_ui_screens_by_profile`.

## What the player sees

- **A profile** (`byviewprofiledialogue`): the player's name, and the installed page `Boneyards/Profile/Personal_NoName.htm` with visits, time, contact, biography, the Darien Crusades title and rank picture, and the ladder standings. The page shows its own defaults until the server answers. A page that fits hides the slider. Okay, Enter and Escape close it.
- **One's own profile** (`byprofileeditdialogue`): contact line, biography (255 characters each) and whether pages are ignored. Okay sends a change and waits, greyed, for the answer. Without a change it closes and sends nothing. A member of a house who asks for another affiliation is asked to leave the house first.
- **The registration** (`byeditregistrationdialogue`), opened from one's profile: a new password, shown as asterisks, and the e-mail address.
- **A side in the Crusades** (`byeditaffiliationdialogue`): honour or terror, for a player in no house. It opens from one's own profile, and when a player who has chosen no side hosts or joins a battle of the Crusades or creates a house. Choosing the side one has closes it. A player whose rank is 2 or more is told that the change costs a rank, and closing that box sends the request.
- The answer to a change is read in a message box: "Profile updated successfully." or "Profile could not be updated. Try again later.", and the same for the registration and the side.

## How it fits

- `ProfileDialogues` asks and changes profiles through the shared Boneyards service, `request_profile` and `submit_profile`, the calls Total Annihilation's profile console makes. A side is asked for with `set_affiliation`, and the War Room session gives `take` the server's answer.
- It is a `WarRoomDialogue` ([`war_room_dialogue.hpp`](../../../../../kingdoms/ui/screens/multiplayer/include/oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp)). Kingdoms' multiplayer screens load its panels, pass it input and draw its pictures. The [War Room session](../../../warroom/README.md) owns it and hands it to the game through the extension table's `online_dialogue`.
- `view_page` opens another installed page in the profile's dialogue, with a title and fields of its own, and `add_page_fields` fills it in as answers come. The War Room session opens [the pages about Darien's territories](../by-misc/README.md) so.
- The page is drawn by the shared Boneyards markup (`oa-boneyards-html`) with its fields put in first. A field may be another player's words: tags in it that change the look of words are drawn, as Kingdoms does, and links, pictures, game pictures and tables are left out. The page and its pictures are installed as loose files.
- Rank pictures come from `anims/bymetaplayer/BYMetaPlayer.tsf` (Crusades ranks, ten a side) and `anims/png ranks/BYPlayerRankIcons.tsf`.

- `profile_page.hpp` gives the markup Kingdoms' rules for pictures: a GIF is read by the game's own reader, a picture of an unknown kind is named on the error output and drawn as a pattern, and a page draws rank pictures unless the request that opened it names another supplier. It draws a page or a listed picture of the installation for the War Room's other dialogues too.

## Tests

- `boneyards-kingdoms-ui-screens-by-profile`: stored cases for the ladder fields a page names and the rank picture it chooses, what the choice of a side does for each side and rank, and each dialogue over a Rover replay: what it loads, sends and tells the player.
- `kingdoms-ui-screens-by-profile-data`: the installed page against the same page with its fields typed in, at places down its whole length, every Crusades rank picture, and the multiplayer screens over every control of the dialogues.
- `kingdoms-warroom-profiles-data` plays them in the running game.
- `native-kingdoms-warroom-biography` opens Edit Profile from News. Six lines fit at 17 pixels apart. A seventh scrolls the first out of view. Typing keeps the caret on the last visible line. Moving left onto the line above leaves the same six lines in view.

## Known limitations

- The [War Room console](../by-war/README.md) opens a person's profile with `view`. The [news console](../by-nni/README.md) opens the player's own with `edit`.
