# The 15-bit random sequence

The random sequence the game draws from: each step sets the state to
`state * 214013 + 2531011` and returns bits 16 to 30 of it, 0 to 32767.
Target `oa-base-rand15`, header `oa/base/rand15.hpp`, namespace
`oa::base::rand15`.

`rand15` draws from the one process stream, which starts from 1 until
`rand15_seed` sets it; `rand15_source` draws from it for a random-source
hook. `rand15_step` steps a state the caller keeps, and leaves the process
stream alone. The Boneyards screens and console and the Kingdoms interface
draw from it.

`base-rand15` checks that the stream's first draws before any seed are
those of the stream seeded 1. `boneyards-screens-galaxy-test` checks the
first draws of the stream seeded 1, a private state stepped beside it, and
the hook.
