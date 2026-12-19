# Kingdoms effect definitions

Effect, explosion and damage-flame definitions.

Target `oa-kingdoms-data-defs-effects`, header `oa/kingdoms/data/defs_effects.hpp`, namespace `oa::kingdoms::data::defs_effects`.

`append_effects` reads each effect section into a `KingdomsEffect`. A section that has no palette, no emitter list, an unknown palette entry or an unknown emitter is left out, and the following section is still read. Picture surfaces, palette handles and emitter operation tables stay empty. Emitter values sit beside the effect because the three emitter records are different sizes.

`append_explosions` appends every class and every child picture pair. `append_flames` appends pairs for the sections `smallflame`, `mediumflame` and `largeflame`. Those names are case-sensitive, and a pair with an empty picture or anim is not stored.

The tests `kingdoms-data-defs-effects` and `kingdoms-data-defs-effects-data` cover the readers. The data test reads the installed files.

`tdf_load_explosions` in `oa/kingdoms/data/defs_effects/animations.hpp` loads the mounted explosion definitions in directory order. The match owns `ExplosionClasses` and `AnimationCache` together. Each `KingdomsExplosionClass` holds the name slot, child count and sequence list slot. Children share cached animations, and loading an explosion clears the low byte of the sequence's repeat flags. An unreadable definition reports an error and the next file is still read. A missing animation stops loading.

The cache retains the first palette bound to each GAF. It selects 1555 or 4444 TAF pictures according to renderer capability. Below 65 MiB of memory, it keeps alternate frames with doubled durations. The cache holds decoded pixels. A GAF's frame records are read when it opens; each sequence's pixels are decoded the first time `sequence` hands it out, from the file's bytes, which the cache keeps until every sequence of the file is decoded. `repeat_flags` reads and sets a sequence's flags without decoding it. TAF pictures are decoded when they open. Device textures belong to the renderer.

`kingdoms-data-defs-effects-explosions` covers the class and picture lifetimes. `kingdoms-data-defs-effects-explosions-data` resolves every child in the installed definitions.
