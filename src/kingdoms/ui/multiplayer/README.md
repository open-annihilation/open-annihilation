# Kingdoms multiplayer screens

The host form takes a player name, a battle name and a password from the command line when they were given. A name that was not given keeps the saved text. A player's name longer than 16 characters is refused, and so is a battle name or a password longer than 15; the refusal does not repeat a password. The form's own fields and the names it saves keep 15. A saved name of 16 characters keeps the first 15.

The Join screen accepts a host name. A name typed there, or `OA_KINGDOMS_JOIN_ADDRESS`, is printed and passed to `resolve()`. The saved `GameOptions/IPAddress` in the preferences file is left as it was.

`kingdoms-ui-multiplayer-capture` reads `captures/2026-12-12-two-client-tcp/host.pcap` and `join.pcap` under `OA_KINGDOMS_CORPUS_DIR`. It feeds the guest's recorded join setup (`0x1E`) and machine-group requests (`0x1F`) to the host room, and the host's recorded setup, roster and ready records to the guest room, and compares each reply with the next unused recorded message of that type. It prints a count for every named type, including a zero. Side is a byte inside `0x1E`. This capture does not change it.

The capture does not hold these records. The row is the line in the network record table, records.tsv:

- `0x05` chat, row 5
- `0x15` team, row 21
- `0x18` speed, row 24
- `0x21` alliance, row 33
- `0x22` reserved loading, row 34
- `0x2E` file, row 46

`0x2D` unit names (row 45) is in the capture and is not fed. The launch `0x26` is compared. Later `0x26` loading progress (row 38) is not emitted by the battle room. Those, the speed byte at a real maximum velocity, and the delta coordinates left by K7.2, stay with K7.5. The screen still stores the version word 17 in `screens/multiplayer.cpp`. No player-limit constant of 8 was found. The roster record is 51 bytes, ten slots.

Target `oa-kingdoms-ui-multiplayer`, header `oa/kingdoms/ui/multiplayer.hpp`, namespace `oa::kingdoms::ui::multiplayer`.

The test `kingdoms-ui-multiplayer` checks the form fill. `kingdoms-ui-multiplayer-capture` checks the room against the capture.
