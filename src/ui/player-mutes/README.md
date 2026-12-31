# Player mutes

`oa-ui-player-mutes` (`oa/ui/player_mutes.hpp`) reads the `.mute` and `.unmute`
lines of [ui.player-mute](../../../docs/mods/standard-hacks/ui.player-mute.md):
which player a name means, what the line mutes, and the answer the player is
shown. The names and the mutes belong to the caller, one of each per player
slot, and the caller leaves out what a muted player sends.
