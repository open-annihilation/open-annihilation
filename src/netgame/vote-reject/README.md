# Votes to reject a player

`oa-netgame-vote-reject` (`oa/netgame/vote_reject.hpp`) keeps the board of
open votes of
[network.vote-reject](../../../docs/mods/standard-hacks/network.vote-reject.md):
who voted, how many yes votes are needed, when a vote ends and which player may
not face another yet. The caller carries the votes to the other machines and
removes the player.
