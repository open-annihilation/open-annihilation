# Opening a Kingdoms network game

The live settings of a Kingdoms network game.

Target `oa-kingdoms-netgame-launch`, header `oa/kingdoms/netgame/launch.hpp`, namespace `oa::kingdoms::netgame::launch`.

`net_get_online_launch_block` returns the settings block for the network game. It is the same block for the life of the process. A battle launched from the War Room fills the block when it starts and clears it when it ends ([launch](../../../boneyards/kingdoms/launch/README.md)). While it is filled, the battle room takes its rules, the options stay locked when the launch locks them, and the battle's menu follows its tournament rule. The match report is the reader of the name in that block.

Loading progress is sent by the battle room on the display clock, not by a helper in this module.

The room's close checks that the host is still present, sets the local entering flag, and clears its own load-screen flag. These steps of that close are not done:

- ending the unit-name exchange
- destroying the file-transfer slots
- the three calls after the entering flag: sending the player setup again, the session step that follows it, and stopping the playing samples
- the three clock fields stored with that flag
- the LoadScreen panel. The loading dialog's destructor closes its own panel on a different path

The test `kingdoms-netgame-launch` checks that the block stays one allocation of the recorded size.
