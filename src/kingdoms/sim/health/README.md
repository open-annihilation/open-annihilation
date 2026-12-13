# Kingdoms unit experience

Target `oa-kingdoms-sim-health`, header `oa/kingdoms/sim/health.hpp`, namespace `oa::kingdoms::sim::health`.

A veteran level is stored as experience only for a unit that gains veteran levels and whose level override is zero. The stored experience is the whole part of (level + one half) times the definition's experience, truncated toward zero. A unit that does not gain veteran levels, or whose level override is not zero, keeps the experience it already has.

This library declares no routine. `src/sim-health-01.cpp` (`health/experience.hpp`) registers none. `experience_not_implemented` is empty, and `not_implemented_routines()` returns it. `level_half` is the half added to the level. `not_implemented` prints `not implemented:` and a name, then ends the program.

`kingdoms-sim-health` prints that empty list and `level_half`, checks the experience fields and the no-veteran flag, and checks that `not_implemented` ends the program and names what it was given.
