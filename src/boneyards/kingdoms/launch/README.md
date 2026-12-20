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

Target `oa-boneyards-kingdoms-launch`, header
`oa/boneyards/kingdoms_launch.hpp`, namespace
`oa::boneyards::kingdoms_launch`.

- `boneyards-kingdoms-launch`: a refused reply stores nothing, a plain
  reply is stored whole with its login name and taken once, a launch
  stored while a battle ends is kept until the War Room is left, a route
  is installed when its launch is taken and removed when that launch ends,
  and a battle request reaches the bound War Room session with the battle it
  names.
- `native-kingdoms-warroom-launch`: two Kingdoms copies, each with an
  online replay whose launch names a relay on 127.0.0.1 and overlay
  addresses 10.66.1.10 and 10.66.1.11, meet in the online battle room,
  play to tick 300 through the local relay and return to the War Room;
  neither side may report a direct packet and the relay must forward data
  frames from both overlays. Further pairs play over plain TCP/IP; start a
  battle themselves, with a chat line, Ready and Play, and leave it with
  Escape; stay in the room while the guest is not ready; leave the War Room
  while looking for a host that opens its room later; and give the wrong
  password.
