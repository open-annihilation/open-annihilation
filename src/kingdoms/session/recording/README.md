# Playback of a recorded Kingdoms game

Reads a game Open Annihilation recorded, a relay log or a rig packet capture, opens each sealed datagram with the Kingdoms condenser, splits it with the Kingdoms record sizes, and sends the opened body again.

Target `oa-kingdoms-session-recording`, header `oa/kingdoms/session/recording.hpp`, namespace `oa::kingdoms::session::recording`.

`read_file` and `each_record` recognise three kinds of file. A recorded game (`.tkd`, [its bytes](../../../../docs/kingdoms/recordings.md)) holds the records of each player in a skirmish, with seat numbers starting at 1. For a network game it holds what one machine sent, direction 0, and received, direction 1. A game cut short by a crash is read as far as it goes. `summarise_game` reads what the recordings list shows of one without opening its records. A relay log, including one stored compressed, is one player's sent stream (`sent_only`). A rig capture is the link, not one player's sends: direction 0 is the first IPv4 source in the file and direction 1 is the other. A source that sent no game record yields none. A file that is none of these is left unrecognised and does not stop the battle. A recognised file that does not open, that holds a record this game does not accept, or that does not send back to the same bytes, does stop the battle.

Sending again means the condenser writes the datagram once more from the opened body. A stored datagram must match the capture byte for byte. A compressed datagram must match, or differ only in the unused literal after the end marker (the engine sends zero there; the capture may hold a leftover).

## Record checks

The reader compares all bytes emitted for fixed records `07 08 09 0b 0c 0d 0e 0f 10 11 12 16 17 18 19 1a 1f 25` (hexadecimal). The session sends aim and fire again. The other fixed records use the shared field visitor with the match's record lengths. A mismatch stops playback and names the frame, type and first differing byte offset, counting from the type byte. During the callback, `Record::rewritten` holds the writer's bytes.

A plain `2c` starts its movement list with the end marker. The match reads the full unit and sends it again, including the tick and length. The loading messages (`2d`) supply the catalogue. The type width includes the empty slot. The installed unit definitions under `OA_KINGDOMS_GAME_DIR` supply maximum velocity and motion. The reader reuses the installed table for the same folder and balance, and resolves the type numbers separately for each recording. Full positions have fixed widths. Only movement deltas use map dimensions.

In the recording corpus, `02 05 06 14 1c 1d 1e 20 24 26 2d` and **only the movement deltas of `2c`** remain owed. Outside the corpus, a missing catalogue, unavailable definitions or a recording that names a mod also leave plain states owed. A sender names slot zero for a carrier that has died, and that state is checked like any other. Other types without a writer are owed by default. `owed_reason` explains the gaps. An owed record alone does not prevent playback.

`kingdoms-session-recording` checks the ten packet captures and both relay logs under `OA_KINGDOMS_CORPUS_DIR`. It compares the rewritten records with the captured bytes, changes one byte of a sealed state to check that the reader refuses it with its offset, and prints the owed counts and byte totals.

## What watching takes

`oa-kingdoms-session-demo` takes this from the reader for playback, one record at a time, in the order the file holds them:

- The records in order for each sender and tick. `each_record` yields every record. `tick` is the tick carried by a unit-state record, or that sender's latest such tick. `seat` is the seat the roster gives that sender, or -1 until a roster names the DirectPlay id.
- The relay log's timing and direction: `delta` is the gap since the previous payload, and `direction` is the log's own direction byte. A rig capture has no delta; `time_sec` and `time_usec` are the packet time, and `direction` keeps the two IPv4 sources apart.
- Sent-only streams against captures. A relay log sets `sent_only`: it is one player's sends, and `direction` is that log's own byte. A rig capture does not set `sent_only`. `direction` is 0 for the first IPv4 source in the file and 1 for the other, so the two ends stay apart. A file yields a direction only when that source sent a game record; the chat captures' records are all from the second source.
- The seat each sender holds, from the roster record in that file, on `Record::seat`. A stream that never carries the roster leaves the seat at -1.

`Read` keeps the counts, the length a player can read (the last unit-state tick, or the record count), and why a file cannot be read. The bytes of each record last only for the `each_record` callback.
