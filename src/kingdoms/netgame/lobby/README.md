# Kingdoms battle room

Target `oa-kingdoms-netgame-lobby`, header `oa/kingdoms/netgame/lobby.hpp`, namespace `oa::kingdoms::netgame::lobby`.

## Connection dialogs and battle menu

`lobby/battle_room.hpp` and `src/net-lobby-01.cpp` handle password prompts,
the direct connection address, hosting and the search for a game.
`BattleRoom` uses the frontend's screens, the desktop's control store and
the game's options. The four saved text fields have room for 15 characters
and a terminator. Launch settings can override all three host fields.
`net_open_select_game` refreshes an open list under the text lock.

`net_on_enumerate_sessions` appends a `ListedGame` to the session's name
table. Each of the three fields starts with a decimal length, so spaces
within names survive. The browser's owner supplies the bounded table.
The battle menu loads a skirmish, network or online screen. Online play
also connects the chat controls and builds the player list from its template.

The four entries in `not_implemented_routines()` need session changes for long names, connection settings, shutdown and search.
Shared shutdown closes the active engine. The lobby owner still needs to
release the other connections and clear the settings buffer and its size.
`colour_free_mark` equals the number of seats. A required service that has
no binding stops the game with its name.

`kingdoms-netgame-lobby` checks dialog controls, saved values, click and
launch behaviour, menu setup, session descriptions and the shared network
session. It also checks the pending names and the missing-service diagnostic.

## Player roster

`lobby/roster.hpp` and `src/net-lobby-02.cpp` manage the seats in `KingdomsGame`.
`net_reset_player_roster` keeps all eleven player-info references and gives
the seats numbered names. `net_init_named_seat` prepares one playing seat
and chooses its name according to the controller and mission.
`net_load_seat_controllers` opens just the ten playing accounts in the saved
game bank. A computer can take its name from the saved side when Name is absent.

The match supplies `RosterHooks` for player info, controller changes, mission
kind, localised strings and chat. A missing call stops the game when reached.
`kingdoms-netgame-lobby-roster` checks the changes to seats and info blocks,
the order of controller changes, the name limits and the saved account walk.

## Game search and seat rejection

`lobby/selection.hpp` and `src/net-lobby-03.cpp` handle two battle room decisions.
`net_copy_search_address` sets the address in the frontend's `SelectGame` dialog.
An empty address searches the subnet. `net_reject_selected_seat` takes the
screen lock and clears the selection on every answer. Confirmation sends the
rejection, names the seat Empty, clears it and announces the roster change.
The match supplies the screen and session services. Confirmation sends the
local player setup to the remaining peers before the roster update.
An ungrouped host requests the group before sending setup.

`kingdoms-netgame-lobby-selection` checks address limits, the rejection
message, changes to the match and the order of the notifications.

## Network launch settings

`lobby/settings.hpp` and `src/net-lobby-04.cpp` use the frontend's
`FrontendMissionSetup` for both the launch profile and the live settings.
`net_load_and_clamp_settings` resolves a bare filename beside the program,
reads the profile and limits the player count, unit count, kingdom and team.
A tournament locks the options. `net_apply_loaded_settings` copies the whole
profile into play only for a nonzero status. `core_set_game_type` changes
the live connection type for every request and the profile only for 1 to 4.

The launch owner supplies the program path and profile reader through
`SettingsHooks`. A missing service stops the game when reached.
`kingdoms-netgame-lobby-settings` checks path selection, limits, failed
reads, the live copy and connection changes.

## Host, readiness and departure

`lobby/seats.hpp` and `src/net-lobby-05.cpp` use the session's ten playing
seats and their setup blocks. Host selection checks status and the host
byte regardless of occupancy. An empty seat or a missing open flag counts
only with a remote player present, all live seats ready and a player count
other than one.

The session handles colour requests and drops players by network id.
`SeatHooks` supplies the remote count and reporter shutdown. Missing
services stop the game when reached. With sending disabled, leaving the
room skips both the drops and reporter shutdown.
`kingdoms-netgame-lobby-seats` checks the seat limits, flags, colour
arguments and order of departure calls.

The host assigns each machine its lowest free group from one to ten.
Only occupied local, computer and remote seats with a playing index hold a
group. `kingdoms-netgame-lobby-groups` checks assignment and the shared
machine flag, including full rooms and out-of-range groups.

The host keeps one owner per colour. It resends local settings when a local
or computer seat changes colour and replies to a remote seat with its
assignment. Guests send their request to the host or broadcast while the
host is unknown. `kingdoms-netgame-lobby-colours` covers the search, release,
ownership changes and messages.

`kingdoms-ui-multiplayer-capture` drives the battle room through each
recorded game. The room reads and writes the player settings (`0x1e`) and the
machine group reply (`0x20`). Those bytes are the recording's, in order, apart
from retransmission counts the test pins. A copy of a settings block into a
record and back is not a check. The room seats eight and, with two players in
it, still sends the two-player recording. The engine record that two copies of
this game exchange is not in any recording.

The room accepts battle-room chat (`0x05`) from any peer, original or
engine, at every stage, and holds each line that arrives before the start
in its chat list in arrival order, with the seat that sent it; the
battle-room screen takes the lines from that list and shows each one
beside the name of the player who sent it. A line that arrives after the
room has handed over to the match goes to the match instead and does not
join the room's list. The room sends the player's own lines to the other
seated players with the line's own bytes and zero bytes after its
terminator, as the capture shows each client accepting the other's line
and playing on. `kingdoms-room-chat` replays the chat captures through
the room and through the battle screen, and checks both directions. A
player changes team in the battle room through `PlayerTeam` (`choose_team`),
sending the player settings (`0x1e`) with the updated team mark so every
peer's roster shows the new team. A host locks a game with a password
through `hostgame` (`password`), storing the folded 16-bit password code
and password flag (`3b 1c 0c` for `"secret"`) in both the session
advertisement and the player settings (`0x1e`); a joiner is prompted on
`entergamepassword`, enters the room on a matching password, and sees the
game's password mismatch notice while remaining in the game list when it
is wrong. `kingdoms-room-team-password` checks both against the captures
and through the battle room screens.

A rejection, three machines arguing over a colour, a machine group of more
than two, a seat past the second, an alliance offer, and chat during play are
still owed: no recording here contains them.
