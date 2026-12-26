# Starting a Kingdoms battle from the War Room

A `launch_game` reply in the Kingdoms War Room starts the battle. The War
Room session stores the reply here (`note_launch`) with the login name,
and the War Room extension hands the stored launch to the Kingdoms
application (`take_launch`), which installs the shared overlay route when
the reply carries an overlay. The application hosts or joins the battle in
its own network room at the reply's address with the reply's session name,
password and mission. The players meet in the online battle room
(`BYBattleMenuMulti.gui`), where they chat, the guest presses Ready and the
host presses Play. The launch ends (`finish_launch`) when the battle is
over, when it cannot be played, or when a player leaves the room, the
search for the host or the War Room, and that removes the route. A launch
stored while a battle plays is kept for the next battle and leaves that
battle's route alone; leaving the War Room drops it (`drop_launch`). When
the relay cannot be reached the route marks it here
(`take_relay_failure`) for the War Room to show the player. A reply with
no overlay takes the plain path and installs nothing.

The reply also names the battle's rules: the units a player may have, a
monarch's death, sight, mapping, cheats, start places, watching, a
tournament, locked options, and the player's kingdom and team.
`read_launch_setup` accepts a signed or unsigned unit limit under `max_units`
or `maxunits`, in that order. Without either number the War Room allows
250 units per player. Other missing rules keep the game's defaults, which
turn watching off in the Darien Crusades.
`take_launch` makes the rules the network game's live settings, and
`finish_launch` clears those. The battle room takes them before it opens. A
battle for the fifth race is refused where The Iron Plague is not installed,
and the War Room tells the player so.

The room holds the players the reply names, two to six, and a battle that
starts by itself waits for all of them. A reply that names fewer than two
sets no limit of its own. A player who presses the kingdom's name passes over
the kingdoms the reply refuses, Creon among them unless the reply allows the
fifth race.

Target `oa-boneyards-kingdoms-launch`, header
`oa/boneyards/kingdoms_launch.hpp`, namespace
`oa::boneyards::kingdoms_launch`.

- `boneyards-kingdoms-launch`: a refused reply stores nothing, a plain
  reply is stored whole with its login name and taken once, a launch
  stored while a battle ends is kept until the War Room is left, and a route
  is installed when its launch is taken and removed when that launch ends.
- `boneyards-kingdoms-launch-crusades-battle`: the rules read from replies
  with and without each field, in and out of the Crusades, against recorded
  cases.
- `kingdoms-app-launch-rules`: the battle room's rules, kingdom and team for
  recorded launches, and the kingdoms a press passes over.
- `kingdoms-app-lan-room`: among its rooms, a launched one that advertises the
  places its launch names and waits for as many players.
- `native-kingdoms-warroom-launch`: two Kingdoms copies, each with an
  online replay whose launch names a relay on 127.0.0.1 and overlay
  addresses 10.66.1.10 and 10.66.1.11. The players type their login, and one
  hosts a locked battle from the host dialogue while the other opens it from
  the list and gives its password. They meet in the online battle room,
  play to tick 300 through the local relay and return to the War Room;
  neither side may report a direct packet and the relay must forward data
  frames from both overlays. With different local limits, both players must
  load the same number of units per seat as the host reports, including
  replies with both spellings, neither, or a limit outside the room's range.
  Matches stopped at tick 300 have no result, so neither side sends a final
  score report. In every pair the host reports the battle's settings and
  players once. Further pairs play over plain TCP/IP; start a
  battle themselves, with a chat line, Ready and Play, and leave it with
  Escape; stay in the room while the guest is not ready; leave the War Room
  while looking for a host that opens its room later; leave the open battle
  room, in which the host stays and waits; and give the wrong password. One
  launched battle is played until a side wins: that side's replay holds one
  score request per listed seat, and the other side's holds none. Two more are
  played so over the relay by players named with thirteen and sixteen letters,
  alike in the first twelve: both programs show both names whole. In two more
  one player leaves by the battle menu, stands in the War Room still signed
  in, and the other wins: the winner reports both seats, the leaver's under
  the id it played with, then reads the page of scores, whose Ok leads to the
  War Room. Every player tells the service once that it left the battle. In
  three pairs the players enter
  the Crusades and ask from the Crusades' war room, and the launch names a
  territory's battle of 250 units, a tournament with nobody watching. One is
  played over the relay until a side wins, and each of its score requests
  names the gathering. One has a locked room, where the host's presses change
  neither the map nor the team and pass over two refused kingdoms, and where
  the battle menu's Control, grey in every battle, does nothing. One has four
  players, two of each side, whose launches name the side's team and kingdoms.
  They play to tick 300 over one relay. Before the first update the two of a
  side are allied and nobody else is, and all four end with the same units.
