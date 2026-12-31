# Transport groups

`oa/sim/transport_groups.hpp` shares Load and Unload clicks out among several
selected transports, one transport for each click. It reads no unit records:
the game describes each transport in a `Transport` and gives the order to the
one chosen.

- `choose_loader` picks the nearest transport with room that has had no click
  yet. `choose_unloader` picks the transport that loaded first.
- `Shares` remembers which transports and units had a click while one command
  lasts, and says after each click whether the command is over.
- `PickupLog` numbers the pickups and the loads given, so that transports
  unload in the order they loaded.

Nothing here is simulation state. It decides which ordinary order a player's
click gives, so it is neither saved nor compared between machines.

`sim-transport-groups` tests each preference with one case.
