# Particle updates

Both games use `oa/sim/particle_steps.hpp` to advance a layer of effects,
walk the active particles and move smoke. Each game supplies its own records,
list links, free list, expiry rules and random draws. A layer checks expiry
before stepping an emitter. A shifted entry is visited in the same pass.

The functions are templates in `oa::sim::effect_particles::steps`.
Link `oa-sim-particle-steps` to use them. Tests in effect-particles and in
the Kingdoms scenario and effects modules exercise the two sets of records.
