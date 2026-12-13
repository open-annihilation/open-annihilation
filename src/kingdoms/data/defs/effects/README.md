# Kingdoms effect definitions

Effect, explosion and damage-flame definitions.

Target `oa-kingdoms-data-defs-effects`, header `oa/kingdoms/data/defs_effects.hpp`, namespace `oa::kingdoms::data::defs_effects`.

`append_effects` reads each effect section into a `KingdomsEffect`. A section that has no palette, no emitter list, an unknown palette entry or an unknown emitter is left out, and the following section is still read. Picture surfaces, palette handles and emitter operation tables stay empty. Emitter values sit beside the effect because the three emitter records are different sizes.

`append_explosions` appends every class and every child picture pair. `append_flames` appends pairs for the sections `smallflame`, `mediumflame` and `largeflame`. Those names are case-sensitive, and a pair with an empty picture or anim is not stored.

The tests `kingdoms-data-defs-effects` and `kingdoms-data-defs-effects-data` cover the readers. The data test reads the installed files.
