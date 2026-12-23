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

`oa/sim/ai_shared/path_search.hpp` holds the path search of Total
Annihilation and TA: Kingdoms. Each game keeps its own cells, nodes and
search record, and passes the shared routine an object that reads and
writes them, so a routine is written once over both.

| Search step | Shared | What each game supplies |
|---|---|---|
| Octant steps | `step_x`, `step_y` | nothing |
| Rounded cell count | `rounded_cell_count` | the map size |
| Scaled distance | `scaled_distance` | its distance weight |
| Heading octant | `heading_octant` | the unit's heading |
| Crossed axis | `crossed_start_goal_axis` | the cells |
| Touched word and bit | `touched_word`, `touched_bit` | its touched words |
| Clearing the touched cells | `last_touched_word`, `clear_marked_cells` | how one cell is cleared |
| Marking a goal cell | `mark_goal_cell` | the mark: Total Annihilation stores 4, Kingdoms adds 4 to the marks there |
| Choosing the nearest goal cell | `mark_goal_cells` | the goal's cells, and where the nearest is kept |
| Move cost by parity | `move_cost_for` | 0x10 straight in both; 0x16 diagonal in Total Annihilation, 0x17 in Kingdoms |
| Step cost | `step_cost` | its turn and terrain costs; the early turn costs 0x4b below a run of 5 in Total Annihilation, and is set from the unit in Kingdoms |
| Expanding a neighbour | `expand_neighbor` | its records and `ExpandRules`: the lowest passable class (1, and 4 in Kingdoms) and the marks that let a blocked cell through (8, and 0x18 in Kingdoms). Kingdoms marks a class 5 cell for the route |
| Taking the best node | `expand_best_node` | how a cell closes: Total Annihilation stores 2, Kingdoms keeps the marks above the state. Kingdoms first raises its distance weight after 100 expansions |
| Tracing the route | `trace_route`, `emit_route` | the direction of a cell, and what it does at each cell: Kingdoms counts the steps and sets the unit's route marks. Its route of two points skips the walk |

Total Annihilation compares the weighted estimate with the goal estimate;
Kingdoms compares the plain one and weights it for the key alone.

These stay in each game, because the routines differ:

- The terrain class. Both read a packed grid after the sight test. Total
  Annihilation has four classes and calls an unseen cell class 2. Kingdoms
  has eight, calls an unseen cell class 5 unless it is next to the unit, and
  looks at what stands on a class 3 cell before it blocks the step.
- The walk round walls that seeds the search. Total Annihilation's runs to
  its end in one call. Kingdoms' stops when its work for the tick is spent
  and carries on later, starts with a straight walk that counts rough and
  steep cells, and gives up after a number of probes.
- The search budget. Total Annihilation gives each player an equal share of
  a fixed credit. Kingdoms shares its budget among the seats with active
  paths, and a seat with units gets five times the share of one without.

`oa/sim/ai_shared/ground_goals.hpp` holds the goals ground units are sent
to: a circle, a ring and a rectangle's border. Each game keeps its own goal
records and passes the values. Rows are named `low_row` and `high_row`,
because one game calls the lower-numbered row the top and the other the
bottom.

| Goal step | Shared | What each game supplies |
|---|---|---|
| Cell to world position | `standing_spot` | the unit's footprint |
| Distance of 18 and 7 a cell | `weighted_gap` | nothing |
| Circle | `circle_contains`, `circle_cost` | the squared radius: Total Annihilation squares whole cells, Kingdoms squares the radius and then rounds |
| Ring, where to head | `mean_range`, `ring_spot` | the unit's position |
| Ring, cell test | `squared_gap` for the outer range | the inner range: a squared count of whole cells in Total Annihilation, the true distance in Kingdoms |
| Ring, search cost | `ring_cost` | the cost inside the inner range: from the weighted distance in Total Annihilation, from the true distance in Kingdoms |
| Rectangle | `border_contains`, `border_cost` | where to head: the middle of the bottom row in Total Annihilation, the border cell nearest the unit in Kingdoms |

`oa/sim/ai_shared/open_list.hpp` keeps the path heap in signed score order.
The owner supplies the storage and payload access. A pending pop lets the
next insertion reuse the root, while a decrease that displaces the root
frees it by its new position. The heap count includes a pending root and
can be smaller than the number of allocated slots.

`ai_shared/placement.hpp` seeds the two placement grids with the caller's
margins and bounded draws. The per-type reset shares the same weights and
unlocked defaults. The caller determines whether a definition is a builder
and supplies a second count table when the game tracks finished units too.

`ai_shared/route_points.hpp` stores and advances ground routes, expands
steering points and checks the search delay. Each game supplies its point
storage, failure event, search accounting and response to invalid requests.
