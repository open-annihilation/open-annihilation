# A battle room's host list

Target `oa-netgame-room-loadout`, header
[`oa/netgame/room_loadout/room_loadout.hpp`](include/oa/netgame/room_loadout/room_loadout.hpp),
namespace `oa::data::mutators`.

The host of a battle room sends its mutator list in the presence record's
mutators field (tag 0x50, see the
[presence record](../transport/include/oa/netgame/transport/presence.hpp)).
`presence_host_items`, `presence_clash_mask` and `presence_options_refused`
write that list and say why an option cannot travel. A guest builds the
host's list from its own Mutators folder with `build_host_loadout`, which
says for each mutator whether it is installed at the host's release and
whether the whole loadout makes the host's digest.

Both games call these: the Total Annihilation battle room
(`src/app/runtime_room_mutators.cpp`) and the Kingdoms network room
(`src/kingdoms/app/src/lan.cpp`). Their tests are the rooms' own checks
(`native-net-room-mutators`, `native-kingdoms-room-agree`).
