# TADR Pathing

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `pathing.tadr` |
| Games | Total Annihilation |
| Area | Pathfinding (`pathing`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Ground units get their routes sooner and give each other room. Up to 64 waiting units are served in a tick, where
3.1c shares one small search budget between all players. A large group spreads out on its way instead of walking
in one line, and two groups that meet pass side by side.

![Two groups of 36 tanks sent at each other through one gap between the rocks, 3.1c on the left and Open Annihilation with the hack on the right. In 3.1c they jam in the gap and drive off in all directions; with the hack they go through and round the rocks and form up on the far side](images/pathing.two-groups.gif)

*The same tanks with the same two orders, four times as fast as play. Left: 3.1c, where the groups meet head on and block the gap. Right: Open Annihilation with this hack.*

## Configuration example

```yaml
hacks:
  pathing.tadr: true
```

## Details

### Who is served

A tick lists the units that wait for a route. Those that never had one, or whose route ran out while nothing
blocks them, come first; those that ask again after 60 ticks come second. Each list goes on from the unit it was
served up to. At most 64 searches begin in a tick, and none begins once the ones before it have looked at 64,000
cells; the units left are served in the next ticks.

The routes reach the units at the end of the tick, in the order the units were chosen. A unit on its way that gets
a new goal is served in the next tick; one whose last search found no way waits, as in 3.1c.

### Crowds

A found route is booked on a map of its player's routes. A later search pays a little for each route that goes its
way or crosses it, and twelve times as much for one that comes the other way. What a unit has passed is taken off
the map again, within 4 ticks. Slow units book more than fast ones, and fast ones mind the bookings more. A player's
units pay only for that player's routes, so a route gives nothing away about anyone else's.

A unit that has stood still for 30 ticks blocks the searches of others, as in 3.1c, but never its own.

### Routes

The search is 3.1c's. When more than 64 units wait, or when the way is crowded, it leans more toward its goal, which
finds a way sooner but leaves needless corners. Each found route is therefore straightened: a stretch gives way to one
diagonal and one straight line where they cost less and cross no blocked ground.

### Other settings

`limits.path-search-budget` has no effect while this is on. With Enhanced Mode on, these searches take the place of
its shared routes; its other features stay as they are.

### Network games

Each machine searches only for the units it plays and sends their movement, as in 3.1c, so a route never has to be
worked out twice. The searches run one after another and always give the same routes from the same game, on any
number of processor cores.

### Implementation notes

- `GroupSearches` in `src/totala/sim/ground-orders/src/group_searches.cpp` chooses, searches and delivers;
  `crowd_routes.cpp` holds the bookings and `straight_route.cpp` the straightening.
- `src/totala/sim/match-runtime/src/group_searches.cpp` connects them to the match. Saves keep the rule-state tables
  `group-search-turns` and `group-search-routes`, which stay out of the shared digest.
- A player's booking map takes four bytes a map cell, made with the player's first search; all of them together take at
  most 96 MiB, and a player left without one pays for no crowd.
- Tests: `search-groups` and `match-group-searches`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `pathing.tadr`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `pathing.tadr: true` | On. |
| `pathing.tadr: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  pathing.tadr: true
```
<!-- END GENERATED: schema -->
