# Shots Pass Through Allies

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `weapons.allied-pass-through` |
| Games | Total Annihilation |
| Area | Weapons (`weapons`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A player's shots fly on through the units of allied players, as they already do through the player's own, so an ally's tank or building in the line of fire no longer takes the hit.

![Three Flashes told to shoot an enemy Solar Collector that stands behind an ally's three Raiders, 3.1c on the left and Open Annihilation with the hack on the right. In 3.1c many of the shots burst on the Raiders and hurt them; with the hack they all fly on, and the collector is destroyed sooner](images/weapons.allied-pass-through.gif)

*Three Flashes attack a Solar Collector behind an ally's Raiders. Left: 3.1c, where the Raiders take many of the hits. Right: Open Annihilation with this hack.*

## Configuration example

```yaml
hacks:
  weapons.allied-pass-through: true
```

## Details

### Behaviour

A shot that comes to a unit, on the ground or in the air, flies on when the player who fired it and the unit's owner are allied at that moment.

- An alliance counts once both players have made it. If Alpha allies Bravo and Bravo has not allied back, their shots still hit each other's units.
- A unit given to another player counts as its new owner's. A shot already in the air stays the shot of the player who fired it.
- Only the hit on the unit changes. A shot that explodes nearby, on the ground, on a wreck or on an enemy still hurts allied units in its blast, as it hurts the player's own.
- Shots no player fired, such as meteors, hit every unit.
- With [air.off-map-targets](air.off-map-targets.md), the same rule holds for aircraft past the map's edge.

### 3.1c behaviour

A shot flies through its own player's units and explodes on everyone else's, allies among them.

### Network games

All machines must use the same setting; it is part of the profile hash.

### Implementation notes

- `passes_through` in `src/totala/sim/weapon-execution/src/projectile_contact.cpp`, which `Match::resolve_projectile_contact` and `Match::strike_off_map_aircraft` in `src/totala/sim/match-runtime` use.
- Tests: `match-mod-rules` (`shots_fly_through_allies`), `weapon-projectile-contact` (`allies`) and the scene of `native-hacks`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `weapons.allied-pass-through`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `weapons.allied-pass-through: true` | On. |
| `weapons.allied-pass-through: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  weapons.allied-pass-through: true
```
<!-- END GENERATED: schema -->
