# Playback of a recorded Kingdoms game

Reads a game Open Annihilation recorded, a relay log or a rig packet capture, opens each sealed datagram with the Kingdoms condenser, splits it with the Kingdoms record sizes, and sends the opened body again.

Target `oa-kingdoms-session-recording`, header `oa/kingdoms/session/recording.hpp`, namespace `oa::kingdoms::session::recording`.

`read_file` and `each_record` recognise three kinds of file. A recorded game (`.tkd`, [its bytes](../../../../docs/kingdoms/recordings.md)) holds what one machine sent, direction 0, and received, direction 1; one cut short by a crash is read as far as it goes. `summarise_game` reads what the recordings list shows of one without opening its records. A relay log, including one stored compressed, is one player's sent stream (`sent_only`). A rig capture is the link, not one player's sends: direction 0 is the first IPv4 source in the file and direction 1 is the other. A source that sent no game record yields none. A file that is none of these is left unrecognised and does not stop the battle. A recognised file that does not open, that holds a record this game does not accept, or that does not send back to the same bytes, does stop the battle.

Sending again means the condenser writes the datagram once more from the opened body. A stored datagram must match the capture byte for byte. A compressed datagram must match, or differ only in the unused literal after the end marker (the engine sends zero there; the capture may hold a leftover). The eight record bodies the field visitor fills are decoded and written again, and the written bytes are compared with the capture. A record whose writer does not emit the captured bytes is counted as owed and named by `owed_reason`. Owed records do not by themselves make the file unreadable.

## What watching takes

`oa-kingdoms-session-demo` takes this from the reader for playback, one record at a time, in the order the file holds them:

- The records in order for each sender and tick. `each_record` yields every record. `tick` is the tick carried by a unit-state record, or that sender's latest such tick. `seat` is the seat the roster gives that sender, or -1 until a roster names the DirectPlay id.
- The relay log's timing and direction: `delta` is the gap since the previous payload, and `direction` is the log's own direction byte. A rig capture has no delta; `time_sec` and `time_usec` are the packet time, and `direction` keeps the two IPv4 sources apart.
- Sent-only streams against captures. A relay log sets `sent_only`: it is one player's sends, and `direction` is that log's own byte. A rig capture does not set `sent_only`. `direction` is 0 for the first IPv4 source in the file and 1 for the other, so the two ends stay apart. A file yields a direction only when that source sent a game record; the chat captures' records are all from the second source.
- The seat each sender holds, from the roster record in that file, on `Record::seat`. A stream that never carries the roster leaves the seat at -1.

`Read` keeps the counts, the length a player can read (the last unit-state tick, or the record count), and why a file cannot be read. The bytes of each record last only for the `each_record` callback.
