# Shared computer-player steps

Steps of the computer player that both games play the same way, over a
record the caller supplies. The record's size is the stride from one entry
to the next. The caller names each field, the bonuses and bases that differ,
and any draw. `oa-sim-ai-shared` (`oa/sim/ai_shared.hpp`, namespace
`oa::sim::ai_shared`) holds:

- the weapon threat score
- the class formed by adding that score's signed low byte to a caller-supplied base
- the build-priority skeleton (21 or 1, the caller's bonus, the owned-count
  factors, water, a trailing add, then 0 or 100)
- scaling a weight byte and storing a limit, each over the types the caller selects
- the downloadable-type walk
- the profile order: the profile text, then each present seat's weight pass
  and limit pass
- clearing the per-type counts, counting one owned unit, and the weighted centre
- one order tick: the countdown, then each task the caller says is due

A draw stays in the caller's callback, so each game keeps its own generator
and its own number of draws. The reset value of the order countdown and the
size of the task list are the caller's too.

`oa/sim/ai_shared/slots.hpp` also supplies `allocate_slot` for a path search
and `squad_size` for squad storage. The heap chooses how to follow a free
link and how to grow. A squad can measure used members or capacity by
choosing the end of its range. The computer player's host supplies the
used range in 3.1c. `sim-ai-slots` exercises both on different layouts.

`oa/sim/ai_shared/open_list.hpp` keeps the path heap in signed score order.
The owner supplies the storage and payload access. A pending pop lets the
next insertion reuse the root, while a decrease that displaces the root
frees it by its new position. The heap count includes a pending root and
can be smaller than the number of allocated slots.

`ai_shared/placement.hpp` seeds the two placement grids with the caller's
margins and bounded draws. The per-type reset shares the same weights and
unlocked defaults. The caller determines whether a definition is a builder
and supplies a second count table when the game tracks finished units too.
