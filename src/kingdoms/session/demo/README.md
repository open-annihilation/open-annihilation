# Watching a recorded Kingdoms game

Readies a recorded game, a relay log or a packet capture for the battle that plays it. The recorded players take seats in a network match, and each of their records reaches the match at the tick it was sent on.

Target `oa-kingdoms-session-demo`, header `oa/kingdoms/session/demo.hpp`, namespace `oa::kingdoms::session::demo`.

`prepare_watch` reads the file once. It returns the map, the recorded players in network id order, the host's rules, the unit limit, the checksum of the unit catalogue the players agreed, and the records the battle takes in tick order. `problem` says why a file cannot be watched. Records of the room and the loading screen are not among them: they have done their work before tick 0.

A relay log (`.rec.zst`, which starts with `CGR1` once decompressed) is one player's sent stream, so it can leave things out:

- The other player has no setup block. `seat_players` gives that player the side whose commander the recorded catalogue names and no other recorded player leads.
- The guest's log does not state the unit limit. The limit is the smallest one whose unit slots hold every unit the guest placed.
- The other player's units are not shown, because nothing in the file describes them.

`seat_players` puts the watcher in the local seat 0, with no units and the whole map in view, and the recorded players in the seats after it, loaded at 100%. `Playback` hands out the records due by a tick, then the players who left by it, and says when the last of both has gone. `release_ended_players` keeps the match from waiting for a player whose stream has stopped.

The battle itself is the game's own. `--play-demo` and Watch on the Library's Replays tab both start it, its frame pump takes the records through `Playback` where a network match receives them, and it pauses with a notice at the last record. `kingdoms-app-playback` and `kingdoms-app-playback-relay` play every corpus recording to its end in that battle. `kingdoms-session-demo` checks the reading and the seats.

## The relay game's last ticks

`513a65dedcef72-second-out` ends with no live units. Its player placed five units (slots 260, 354, 381, 392 and 399), and the log holds a death record for each. The last is the monarch's, in slot 260, on tick 16664. The log goes on to tick 16971 with nothing left alive.

`513a65dedcef72-steve-out` places 61 units. 15 die in play, and the other 46 die together on tick 16986, its last, when the player leaves.
