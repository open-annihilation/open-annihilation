# Effect particles

`oa::sim::particles_shared::System<Records>` runs the emitter layers. A game
supplies its world, clock and environment, effect host, vector and box,
emitter and particle types, draw items, class and sprite tags, and the
timing, movement and colour constants. A sequence can be a pointer or a
handle. Its zero value means absent. The game supplies `frame_count`.
[Total Annihilation's binding](../../totala/sim/effect-particles/src/particles.cpp)
shows the complete set.

The world owns the layer rings, emitter storage and five fixed particle
pools. The layer array sets the number of layers. The world sets
`pool_capacity`, `evict_above` and `layer_slots`. A spawn takes an emitter
slot before drawing its random values. A full particle pool drops the new
particle after those draws. A layer evicts the oldest emitter when its count
already exceeds the threshold. The free list reuses returned slots first.

The rule `spawn_stationary_on_zero_divisor` selects what happens when a
flame's scaled travel time or a wake's doubled distance is zero. When
enabled, the first particle spawns with zero velocity and the emitter joins
its layer. Total Annihilation releases the slot without drawing randomness.

Use the spawn functions for trails, spray, flames, wakes and smoke.
The queue functions also take two boxes for spray, a lifetime for wakes
and spray, and a hold for feature smoke. `tick_particles` removes finished
emitters before stepping the rest in order. Individual steps and the
`step_particles` walk are also available separately. Feature smoke continues
past its deadline. `draw_layer` visits items in order and leaves projection
and visibility to the renderer.

The forward-list overload of `step_particles` erases a particle when its
step returns true. The ring overload takes a store with `nodes` and
`free_head` and a chain with a one-based `sentinel` and `count`. The low
byte of each step result says whether to keep the particle. A removed node
joins the free chain at its head. Both overloads use `walk_particles`,
which saves the successor before unlinking each spent particle.

`start_puff` draws the lifetime from a frame cap, then calls the same
initializer for both games.

`System<Records>::init_puff(puff, point, period, limit, kind, steam)`
preserves both flags on a flagged puff. `drift_puff(puff, game, host, rise)`
moves it with the wind and returns whether it still lives. A flagged puff
ends when a frame change reaches the supplied limit exactly. A puff with
a sequence ends at or beyond its limit.

`emit_sfx<Event>` refreshes visible units, transforms the piece points and
delivers script events to the game's sink. A sink with `other_effect` can
handle additional codes using the same points. Each game decides how
to draw or store the events. Debris and explosion sprites remain separate.

`sim-particles-shared` exercises a two-layer world with different record
layouts, sprite handles, class tags and limits. It checks nano steps, pool
exhaustion, eviction, drawing, and script dispatch. `effect-particle-stream`
checks the random draws and the complete sequence of draw items across
200 ticks with all six emitter classes.
