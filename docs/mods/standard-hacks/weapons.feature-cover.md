# Scenery Stops Every Shot

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `weapons.feature-cover` |
| Games | Total Annihilation |
| Area | Weapons (`weapons`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A tree, rock, wreck, dragon's tooth or spire that stands in a shot's way always stops it and takes the damage, whatever the weapon. In 3.1c most shots already stop there, but a fast laser can pass through a feature, and a laser or machine gun that stops on a wreck or a wall seldom hurts it.

![Two Light Laser Towers told to shoot enemy Solar Collectors behind a row of trees, with the hack off on the left and on on the right. Off, the lasers pass through the trees and the collectors close up and burn; on, the trees catch fire and the collectors stay whole](images/weapons.feature-cover.gif)

*Light Laser Towers attack Solar Collectors behind a row of trees. Left: as in 3.1c, where the lasers pass through the trees. Right: with this hack the trees take the hits and burn.*

## Configuration example

```yaml
hacks:
  weapons.feature-cover: true
```

## Details

### Behaviour

- A shot meets a feature when it comes into one of the cells of the feature's footprint below its top, or falls below the top over one. The top is the feature's `height` over the lower ground height of that cell. The shot goes off at that point, so its blast, smoke and sound are there.
- The whole way a shot flies in a tick counts, not only the point it reaches. However fast it is, it cannot pass through a feature.
- The feature the shot goes off on takes the weapon's damage wherever on its footprint it is hit. Damage to everything else in the blast is as in 3.1c. A weapon that starts fires sets a tree alight.
- An indestructible feature stops the shot and takes no damage.
- A feature's `height` counts in full, up to 32,767.
- A shot above the top flies on. Dragon's teeth are 20 high, so a tall tower still fires over them.
- A weapon whose shots fly on after they explode (`noexplode`), such as the D-gun, goes off on each feature cell it comes to and flies on.
- A weapon with `unitsonly` passes through features, as it passes through the ground.
- A shot fired from a muzzle that is already inside a feature's cell leaves that cell freely.

Units aim and fire as in 3.1c. They do not hold fire at a target behind a feature, and they do not move to get a clear shot. Lasers that stand close behind a wall or a wreck taller than their barrel wear it down.

### 3.1c behaviour

A shot is tested against the feature of the cell it is over once a tick, below the same top. These shots stop on a feature:

| Shot | Stops | Hurts what it stops on |
| --- | --- | --- |
| Shells, rockets, missiles and torpedoes | Yes | When the blast reaches the middle of the feature, or the middle of its footprint counted from the cell that was hit |
| Lasers, lightning and machine guns | Yes, except the fast ones below | Seldom: the blast of most is 4 wide to each side |
| Shots that cover more than 16 map pixels a tick (`weaponvelocity` over 480), such as the light and heavy lasers | Not when they step over it between two ticks | As above |

A feature's height is kept to 255. One of 300 stands 44 high to a shot, and the tallest spires and ruins of some maps are like that.

### Network games

All machines must use the same setting; it is part of the profile hash. The machine that plays the shooter's units decides the damage to a feature and tells the others when it is destroyed, as in 3.1c.

### Kingdoms

This hack does not change Kingdoms, which has little need of it. It moves a shot at most 16 map pixels at a time and tests each of those steps, and the feature in the blast's own cell always takes the damage. It keeps a feature's height to 255 as 3.1c does.

### Implementation notes

- `feature_in_step` in `src/totala/sim/weapon-execution/src/projectile_contact.cpp` walks the cells of a step. `Match::strike_feature_in_step` and `Match::resolve_projectile_contact` in `src/totala/sim/match-runtime/src/tick_projectiles.cpp` use it. A shot that stays over one cell costs nothing more.
- `FeatureDefTable::height_high` keeps the part of each height that the feature record has no room for. The hack adds nothing to saved games or the state digest.
- Tests: `weapon-projectile-contact` (`steps`), `match-mod-rules` (`scenery_stops_shots`, `scenery_stops_every_kind_of_shot`) the scene of `native-hacks`, and `native-scenery-cover`, which fights through scenery over a network, a save and a recording.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `weapons.feature-cover`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `weapons.feature-cover: true` | On. |
| `weapons.feature-cover: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  weapons.feature-cover: true
```
<!-- END GENERATED: schema -->
