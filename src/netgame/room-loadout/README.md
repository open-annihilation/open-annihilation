# A battle room's host list

Target `oa-netgame-room-loadout`, header
[`oa/netgame/room_loadout/room_loadout.hpp`](include/oa/netgame/room_loadout/room_loadout.hpp),
namespace `oa::data::mutators`.

The host of a battle room sends its mutator list in the presence record's
mutators field (tag 0x50, see the
[presence record](../transport/include/oa/netgame/transport/presence.hpp)).
`presence_host_field` writes that list with its digest, returns each
mutator's clash mode for the field beside it (tag 0x52), and
`presence_options_refused` says why an option cannot travel. A guest builds the
host's list from its own Mutators folder with `build_host_loadout`, which
says for each mutator whether it is installed at the host's release and
whether the whole loadout makes the host's digest.

What a machine did with the list, whether it waits for the rest, lacks a
package, built it or failed, is a `RoomListState`, and
`presence_state_field` turns it into the field the machine sends.
`presence_keep_field` puts a field in the record only when the record
accepts it.

Both games call these: the Total Annihilation battle room
(`src/totala/app/runtime_room_mutators.cpp`, and `src/totala/app/netgame/runtime_net.cpp`
for the record) and the Kingdoms network room
(`src/kingdoms/app/src/lan.cpp`). They differ in four arguments:

| | Total Annihilation | Kingdoms |
|---|---|---|
| a mod whose version the record refuses | sent without the version | left out |
| a field too large for a record of its own | kept; the whole record's size is settled last | left out |
| the clash mode when neither the player nor the manifest names one | the player's preference | Replace |
| a guest with part of the list | waits, each package not known yet | lacks the list |

`net-room-record` pins the Total Annihilation room's bytes and
`kingdoms-app-lan-room` the Kingdoms room's, each for a whole list, a
missing package and a partial list. The rooms' own checks
(`native-net-room-mutators`, `native-kingdoms-room-agree`) play them.
