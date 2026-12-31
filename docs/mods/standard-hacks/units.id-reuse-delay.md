# Unit Slot Reuse Delay

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `units.id-reuse-delay` |
| Games | Total Annihilation |
| Area | Units (`units`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 2 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A dead unit's slot is not handed to a new unit until a delay has passed since its death. Late network records about the dead unit then cannot reach a newly built unit in the same slot. 3.1c reuses a slot as soon as it is free.

With `round-robin`, a player's new units take the places of the player's range in turn: first the places never used, then the one that has been free the longest.

![Chart, measured in a skirmish on the base game: a Flea dies in slot 2 and a Peewee is placed every 15 ticks; off, slot 2 goes to the Peewee placed at tick 75; with the default 150 ticks, to the one placed at tick 225](images/units.id-reuse-delay.png)

## Configuration example

```yaml
hacks:
  units.id-reuse-delay: true   # wait 150 ticks
```

```yaml
hacks:
  units.id-reuse-delay: 90     # shorthand: wait 90 ticks
```

```yaml
hacks:
  units.id-reuse-delay:
    round-robin: true          # wait 150 ticks and take the places in turn
```

## Details

**Recording a death.** When a dead unit's record is torn down, the engine records the tick from which its place in the owner's unit range may be taken again: the current game tick plus `ticks`.

**Creating a unit.** A creation on this machine that names no slot takes the first free place whose reuse tick the game tick has reached; the comparison is signed. When no free place has reached its tick, the creation fails, as it does when the range is full. A creation that names its slot is not held back. This covers a unit another machine created, whose record names the slot, and a unit restored from a save.

**Quirks the engine reproduces.**

- A creation or a death at game tick 0 first clears every reuse tick.
- The tick goes in the row of the player numbered by bits 8 to 23 of the unit's capture cooldown, at the unit's place in its owner's range. That number is 0, the first player, for every unit not handed over 256 or more ticks ago. A number past the last player records nothing. Only that row's own creations wait.
- `ticks: 0` keeps no state and behaves as 3.1c.

**Taking the places in turn (`round-robin`).** Each player has a queue of freed places and a mark that moves once through the player's range.

- A creation on this machine that names no slot moves the mark up from where it stands to the first place that is free and not in the queue, and takes it. No late record can name such a place.
- Once the mark has reached the end of the range, the creation takes the place at the head of the queue, the one free the longest, if at least `ticks` ticks have passed since its death. If they have not, no other place has waited long enough either, and the creation fails.
- A place at the head that has waited but holds a unit leaves the queue, and the next one is tried. That happens when another machine's record has named the place meanwhile.
- A death puts the place at the end of the queue of the player who owned the unit, with the tick of the death. The capture cooldown plays no part. A place already in the queue keeps its turn and its first tick.
- A creation or a death at game tick 0 first empties every queue and puts every mark back.
- `ticks: 0` takes the places in turn without a wait.
- A shot another machine reports is launched the way the weapon in the firing unit's slot flies here (in an arc, straight up, in a line, or dropped), not the way the weapon the report names does. The two differ only while this machine holds a unit of another type in that slot. A meteor has no firing unit and flies as its report says.

**3.1c behaviour.** A local creation takes the first free slot at once.

**Network play.** Each machine applies the delay to the creations it makes for its own players. Other machines create the unit in the slot the owner's record names. The delay is simulation state, and all machines must agree on `ticks`, which is part of the network hash. The reuse ticks are a rule-state table, `unit-slot-reuse`: one signed 32-bit tick per place in each player's range. With `round-robin` the table is `unit-slot-queue`: per player the mark, the head and the end of the queue, then per place the one freed after it and the tick of its death. The table is folded into the game's digest and kept in saves.

### Implementation notes

- The profile record is `rules().units.id_reuse_delay` (`enabled`, `ticks`, `round_robin`).
- `Match::keep_unit_rules` in `src/totala/sim/match-runtime/src/unit_rules.cpp` allocates the table, registers it as rule state, and hands it to unit creation as `sim::unit_spawn::SpawnRules::reuse_ticks` and `reuse_delay_ticks`, or as `place_queue` with `round-robin`.
- `create` and `record_slot_death` in `src/totala/sim/unit-spawn/src/spawn.cpp` use the table.
- `Match::apply_shot` in `src/totala/sim/match-runtime/src/tick_host_weapons.cpp` launches reported shots.
- Tests:
  - `unit-spawn` (`slot_reuse_waits_for_its_tick`, `places_are_taken_in_turn`);
  - `match-unit-rules` (`slot_reuse_waits_in_the_match`: the waiting place, the digest, save and restore; `slots_go_round_in_the_match`);
  - `match-event-hooks` (`applied_shot_of_another_weapon`);
  - `data-mod-profile` (the shorthand, the default and the bounds; `test_late_parameter`, the hashes `round-robin` leaves alone).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `units.id-reuse-delay`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `units.id-reuse-delay: true` | On, every parameter at its default. |
| `units.id-reuse-delay: {ticks: 150}` | On, the parameters named set and the rest at their defaults. |
| `units.id-reuse-delay: {preset: baseline}` | On, starting from a preset; parameters named beside `preset` replace its values. |
| `units.id-reuse-delay: 150` | On, the shorthand: a bare value sets `ticks`. |
| `units.id-reuse-delay: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `ticks` | `int` | ticks | `0` to `30000` | - | `0` | `150` | `fixed` | `sim` | - |
| `round-robin` | `bool` | - | `true`, `false` | - | `false` | `false` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

- `round-robin` was added after the entry was released. A profile that leaves it at `false` keeps the hashes it had.

### Presets

| Preset | Values |
| --- | --- |
| `baseline` | `{ticks: 0, round-robin: false}` |

`baseline` sets every parameter to its 3.1c value: the hack is on and plays as 3.1c.

### Shorthand

A bare value sets `ticks` and leaves the rest at their defaults: `units.id-reuse-delay: 150` is `units.id-reuse-delay: {ticks: 150}`.

### Every parameter at its default

```yaml
hacks:
  units.id-reuse-delay:
    ticks: 150
    round-robin: false
```
<!-- END GENERATED: schema -->
