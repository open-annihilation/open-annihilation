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
- the downloadable-type walk, once for weights and once for limits
- the profile order: the profile text, then each present seat's weight pass
  and limit pass
- clearing the per-type counts, counting one owned unit, and the weighted centre
- one order tick: the countdown, then each task the caller says is due

A draw stays in the caller's callback, so each game keeps its own generator
and its own number of draws. The reset value of the order countdown and the
size of the task list are the caller's too.

Setting `OA_AI_SHARED_COUNT` makes the process print, as it exits, how many
times each of these steps was entered.
