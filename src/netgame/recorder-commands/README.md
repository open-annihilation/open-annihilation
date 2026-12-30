# The recorder's chat commands

Target `oa-netgame-recorder-commands`, header
[`oa/netgame/recorder_commands.hpp`](include/oa/netgame/recorder_commands.hpp),
namespace `oa::netgame`.

`parse_recorder_command` reads a line such as `.record friday`: the command,
matched without case, and the words after it. The other functions say what a
command needs and whether its words name a player.

The Total Annihilation battle room and match read every command
(`src/totala/ui/frontend-multiplayer/src/battleroom.cpp`,
`src/totala/netgame/match/src/net_match.cpp`). The Kingdoms battle room reads
`.record` (`src/kingdoms/app/src/runtime_netgame.cpp`,
`src/kingdoms/ui/screens/multiplayer/src/multiplayer.cpp`). The test is
`net-recorder-commands`.
