# Data layout

The names a game reads its data by. Target `oa-data-defs-layout`, header
`oa/data/defs/layout.hpp`, namespace `oa::data::defs`.

`DataLayout` holds the directories a mod may rename, the extension of unit
files, the map section that places units, the build version and the side
names. Its defaults are Total Annihilation's. The map checks and the mutators
take one as a parameter, so they read either game's files.
