# Brains

A brain is a package that plays a computer player. It is a Lua 5.4 script
in the engine's sandboxed script host, called on the simulation's ticks and
unit events, giving orders through the same paths a player's orders take.
Brains are opt-in. The engine's own computer player stays the default and
stays in the engine. A brain plays only on a seat a player set to it.
Classic is an example, written in Lua, that plays as that computer player
does, and Classic Kingdoms is the same for Kingdoms. Neither is a
replacement.

A brain gives only the orders a player could give. It plays only its own
seat. It runs only on the machine that seats it, and it has no file,
network or clock of its own. Other machines, and a recording played back,
mirror the seat's units. They do not run the script.

The format is [the OABrain standard](oabrain-standard.md). Writing one is
[Writing a brain](authoring.md), and the workbench to write it in, a match
of computer seats with panels, an editor and reload, is
[Brain Lab](brain-lab.md). Playing with one is
[Playing with brains](../playing-with-brains.md). Where a package
installs, and how a registry serves it, are
[Packages](../registries/packages.md). The catalogue entry is
[the catalogue](../registries/catalogue.md). Choosing a brain on the
command line is [the command line](../command-line.md).

## Kingdoms

A Kingdoms brain is a package from the brain library, seated through the
shared host. `builtin` is the original computer player. `--brain-match`
names two seats the way Total Annihilation does: `builtin`, an installed
id, or a folder. `--brain-map` names the map when `--terrain` was not given.
The example is [Home Levy](../../brains/examples/home-levy/README.md).
It plays the side its seat is given: the monarch stays home, builds yards
and an income building from that monarch's own menu, and those fighters
engage whatever the seat can see. The measured matches against `builtin`
are in [A Kingdoms brain](authoring.md#a-kingdoms-brain). They are a
starting point, and the built-in player is not beaten there.

`brain.interface(2)` is required. Mana is `me.resources`, one row named
Mana: stored, storage, produced, requested and surplus. Spent is absent.
`game.sides` lists the sides. `me:units()` lists the seat's units, and
`unit.monarch` is true for that seat's monarch. Spell names are not on
this host.

Orders use the same calls as Total Annihilation. Each call is played as
the Kingdoms order of that name. `unit:build`, `unit:queue` and
`unit:requeue` name the type by its unit name, and the unit's build menu
must hold it. `unit:queue` and `unit:requeue` change the unit's build count
as the build menu's buttons do. Kingdoms has no stockpile order:
`unit:stockpile` returns false and gives nothing. A match ends when a monarch dies, or when
the tick count is spent with both monarchs alive.

Classic Kingdoms, in
[brains/classic-kingdoms](../../brains/classic-kingdoms/README.md), is the
game's own computer player written in Lua, as Classic is in Total
Annihilation: the same orders on the same ticks, draw for draw. It comes
with the game and is offered in the brain menu without being installed. It
plays only a seat that is set to it. Classic itself plays Total Annihilation
and is not offered in Kingdoms.

What Classic Kingdoms reads and writes is the global `kingdoms`, the unit,
type, weapon, squad, table, map and order calls of
[8.5 The kingdoms library](oabrain-standard.md#85-the-kingdoms-library).
Every Kingdoms brain has them.

`--brain-shadow` seats a brain beside the built-in player in Kingdoms too:
[the command line](../command-line.md#--brain-shadow).

A Kingdoms brain owes a slow turn, rests and stops by the rules of
[5.2 Budgets](oabrain-standard.md#52-budgets), and one the Library has
updated is seated past its `.backup`, as in Total Annihilation.

The report is the shared
brain-match report. Its metal columns carry mana. Energy stays 0, and
built, lost and kills stay 0. A seat with no brain is still the original
computer player.
