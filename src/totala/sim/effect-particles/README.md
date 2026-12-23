# Total Annihilation effects

The match owns an `EffectWorld` with ten emitter layers. Its spawn, tick
and draw functions use the [shared particle system](../../../sim/particles-shared/README.md)
with the match clock, wind, gravity, sea level, effect sprites and random
stream. The game keeps 1,000 emitter slots and evicts the oldest emitter
when a layer already holds more than 400. Mods can change both limits
through `size_effect_world` before the first tick.

Explosions, flashes, debris and shattering use separate records in the same
world. The renderer visits particles and explosions without advancing them.

`effect-particles` checks lifetimes, movement, colour, pool limits and draw
order. `effect-particle-stream` pins a mixed sequence of spawns and draws.
`effect-explosions` checks the explosion and debris records.
