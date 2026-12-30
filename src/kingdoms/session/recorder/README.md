# Recording a Kingdoms game

Keeps the players' local records in a skirmish. In a network game it keeps every datagram sent and received, sealed as the network carries it, with what this machine's player did. Nothing is sent to the other players. [Kingdoms recordings](../../../../docs/kingdoms/recordings.md) gives the file's bytes.

Target `oa-kingdoms-session-recorder`, header `oa/kingdoms/session/recorder.hpp`, namespace `oa::kingdoms::session::recorder`.

- `Recorder` listens from the opening of the battle room. It holds the room's datagrams in memory, up to 16 MB, because the file is named after the map and the room may close without a game. `open` writes them out, and each later datagram goes to the file. The file is brought up to date about once a second, so a crash leaves a recording that plays as far as it goes. A failed write ends the recording and never the game.
- `import_relay_log` turns a log of Core Prime's relay into the same file beside it, joined with the folder's other logs of that game. Given a second path it writes that file instead, always anew, which is how a log is exported. The logs are held in memory together, so those of one game that take more than 256 MB of the recording are refused. One log always fits.

For a skirmish, the battle owns the recorder. It keeps the starting seats and unit catalogue checksum, then the game records of each player, including the computer players. The network room (`LanRoom` in `src/kingdoms/app`) owns the recorder and hands it the datagrams. Both ask `problem` for a refused write, the last one that `finish` makes included, and the game tells the player. The format itself is in `oa/kingdoms/session/recording/game_file.hpp`, which the reader shares.

The test `kingdoms-session-recorder` records a stored relay game again and requires every record back unchanged.
