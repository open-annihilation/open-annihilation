# A Kingdoms network session

The identity a Kingdoms session publishes on the shared transport: application
identity, flags, the published player limit and the seat limit, the join
version words, and a session name of three length-prefixed fields. The battle
room supplies the four user words from the host's player information.
`lan.cpp` binds this identity when a local network game opens and publishes
the name and user words when the host advertises, and again when the host
chooses another map. `engine_short_name` and
`engine_named` mark and recognise the short name an Open Annihilation
machine registers, which the game itself does not read.

Target `oa-kingdoms-netgame-session`, header `oa/kingdoms/netgame/session.hpp`,
namespace `oa::kingdoms::netgame::session`.

The test `kingdoms-netgame-session-data` compares a hosted session's
enumeration answer and join block with those of a recorded game of two
players. It also joins that game's host, after its messages are changed to
name its router, and checks that the joiner sends to the ports the host
listens on. It skips when `OA_KINGDOMS_CORPUS_DIR` is unset.

This module ends where a player is seated. The application's `LanRoom` runs
the session from there to the end screen.
