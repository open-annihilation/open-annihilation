# Kingdoms multiplayer screens

The main menu opens `Screens` from `oa/kingdoms/ui/screens_multiplayer.hpp`.
The library is `oa-kingdoms-ui-screens-multiplayer`, in
`oa::kingdoms::ui::screens_multiplayer`.

The connection screen reads the installed controls. It opens the host, address
and password dialogs over the list of games. Blank addresses search the local
network. Names resolve to IPv4 before the address enters the saved field.
The box for hosting a game opens with the caret in Game Name, the entry its
file marks as active. Tab goes on to Password, Player Name and round again. A
held Tab moves one entry, where the original game's keeps moving: this difference
is deliberate.
Host Game, Join and Main Menu save the player's name, and the Host box's OK also
saves the game's name and password. `Session::save_texts` gives them to the
application, whose next visit starts from them. A player who comes from a room or
its battle gives the name again, as in the original game.
The frontend filters sessions, fills the selected game's details and checks
the player's name, version, expansion and password before joining. The scroll
buttons move the view. A track press uses the installed step. Holding the
track repeats it and dragging the thumb keeps capture outside the list.
Page Up and Page Down also move the selected game.
Captions, help lines and prompts are in the interface language. The connection
screen and the dialogs over it show the help text of the control under the
pointer, each on its own help line. A long sentence wraps, and the line reaches
up for a second row when its box is too low. The values under Game Information start
at the left, beside their headings, and a map's name has its capitals
(`screens_skirmish::titled_map_name`). `front_box` names the box that dims
what is behind it: the front one of several, once, and not one that covers
the whole screen. `backdrop` gives the picture that a War Room dialogue has behind
it in place of the screens there. `show_hint` lays a hint beside a control until the next key
or press. Escape then closes only the hint. Accepting an
offline connection continues online. Acknowledging a failed join searches again.

The War Room's dialogues open over its first console. `Session::war_room_dialogue`
supplies the one in front (`oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp`). The screens
load its panels, the installed ones or a panel of its own (`WarRoomDialogue::layout`), pass it presses and typed text, move its page slider and draw
its pictures. They show its notices and questions in the installed message
boxes. A box grows into the paper around it when `Session::text_height` says its
words need more room, and takes the menus' small font when that is not enough.
The strip at the top of a console turns through the installed `BYAdBanners`
pictures, one every 30 seconds, since no server supplies others. A password is drawn as asterisks. A dialogue can also give the rows of
its list boxes, name an installed window that stands on its panel, and end the
visit. A row can have its own font, colour, pictures and shades.
A list of people or numbers can have headings, and the further rows of wrapped
words can begin with something, such as spaces. Under a notice the dialogue's
screens go on changing. An entry of one line is drawn as in the game's other
forms: it slides with the caret, which stands before the letters. A press on a
row tells the dialogue its place, the button and whether it is the second of a
double click. A list of wrapped words that asks for `menus` takes the secondary
button alone, and the press names the dialogue's row, not the line it broke
into. A dialogue with a map gets the pointer's place as it moves, single
and double presses beside its controls, and each key before the entries and
lists do. Enter goes to the dialogue before the panel's button, and Escape
closes a panel that has no button for it. Typed text and the rows take any
script the menu's fonts and the bundled ones hold. Lists, scroll bars, radio buttons and typing use the toolkit's panel
parts (`oa/kingdoms/ui/gui/panel_parts.hpp`).

The battle room focuses Chat on arrival and on return from another panel.
Enter clears the edit, sends ordinary text through `Session::chat` and
shows it under the local player's name. The room takes incoming seat numbers
and messages from `Session::receive_chat`. The list follows the latest line.
The menu supplies the same face for wrapping and drawing. A word wider than
the line stops automatic wrapping. Explicit newlines still separate rows.
Outside a gathering, `+whisper` displays a local notice. The room sends
`+p` and `+page` through `Session::page`. None of these commands appears
in public chat. The room keeps `.record NAME` local. Play returns the
name for the recording writer.

The host can choose a map. Guests can inspect it. The room controls and
Game Information use the same settings, from the match when available.
The host's changes include line of sight, map rules and the unit limit, which
goes up to `Session::unit_ceiling`.
A restricted seat cannot change them. The cheat switch stores the host's
choice. The check mark and the match's apply and clear calls follow the
mission's permission to use cheats. Game Information switches between
briefing and settings. The match supplies the
F2 control dialog, late player and boot queue. The host sees eligible players
beside the boot checkboxes. The match's message service can supply the pending
question and answer callback in `Session::confirmation`. Completing the queue
returns to F2. The session supplies map settings and briefing lines. The tabs
and OK stay on the parent dialog while the embedded page changes.
`ui_cancel_watch` applies the watching choice on OK and asks about checked
players in turn. Cancel leaves the player's choice alone.

The Recordings button asks the session for the recordings
(`Session::open_recordings`). The game opens the Library's Replays tab over
the connection screen, which stays as it was underneath. The Library draws
the button (`oa/ui/library/recordings_button.hpp`).

The application's own session is `LanRoom` (`src/kingdoms/app/src/lan.hpp`). It
searches the chosen address, or the local networks when none is given, and lists
every compatible game it finds. Its room has eight rows for people and computer
players. The host names the game and can set a password. Everyone keeps their own
player name.

- The host chooses any installed map, the rules and the unit limit, closes rows
  and can put another machine's player out of the room.
- Any player may seat computer players, choose their own side, colour and team,
  and watch instead of play. Guests mark themselves ready.
- Play needs two players and every guest ready.
- A launch from the War Room can lock the map, rules and teams. Its room has at
  most six places.

The application checks the same expansion files as the campaign before allowing
Creon. A match with `--match-ticks` starts without the connection screen, unless
a War Room session is named. The application records a battle itself when the
player's setting asks for it, under the name `.record` gave.

A caller can supply a session of its own in `Launch::multiplayer`. Only such a
session gives this module scores and player timeouts. The leaderboard then uses
the installed layout, and Reject sends the timeout decision to the match.

Run `kingdoms-ui-screens-multiplayer` for control dialog events and
`kingdoms-ui-screens-multiplayer-data` for installed screens, menu navigation,
address and game selection, hosting and the Recordings button. Its `multiplayer_journey`
sends pointer and key events through the headless application. It hosts,
returns to the list, joins a password-protected room in a separate visit,
and exercises the F2 controls, scores and timeouts.
On Linux, `interactive_lan` also opens a room, leaves it, then discovers and
joins a second host on loopback. The address check exercises a failed search
before either room opens.
