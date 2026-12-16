# Kingdoms unit experience

Target `oa-kingdoms-sim-health`, header `oa/kingdoms/sim/health.hpp`, namespace `oa::kingdoms::sim::health`.

`veteran_level` reads the signed whole number of experience steps up to a match limit, initially ten. A nonzero numeric override gives that limit, even for a negative override. No-veteran units always return zero. A zero divisor or an unrepresentable signed quotient ends the match.

`set_veteran_level` stores a veteran level as experience. The caller passes the definition the unit's def reference names. A unit that does not gain veteran levels keeps the experience it has, and so does a unit whose level override is a number other than zero, including an infinity. Zero of either sign, and a value that is not a number, are not an override. The stored experience is then the whole part of (level + one half) times the definition's experience. The product is rounded to a 53-bit significand, truncated toward zero, and the low 32 bits are kept. The definition's experience is read as a signed count.

`level_half` is the half added to the level. `experience_not_implemented` is empty, and `not_implemented_routines()` returns it. `not_implemented` prints `not implemented:` and a name, then ends the program.

`kingdoms-sim-health` checks that the list is empty, checks the stored experience for levels, steps, the no-veteran flag and level overrides, and checks that `not_implemented` ends the program and names what it was given.
