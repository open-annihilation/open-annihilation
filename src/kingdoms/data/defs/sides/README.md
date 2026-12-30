# Kingdoms side definitions

Reads the side definition file into the sixteen side records a match holds.

Sides are taken in order from SIDE0 until a number is missing. Each side keeps its name, prefix, commander, god, under-attack sound and delay, track numbers and fog colour, and the palette and pictures it names.

Target `oa-kingdoms-data-defs-sides`, header `oa/kingdoms/data/defs_sides.hpp`, namespace `oa::kingdoms::data::defs_sides`.

`load_text` parses the file and `store` copies the records into a match. The test `kingdoms-data-defs-sides` checks one file's fields, and `kingdoms-data-defs-sides-data` checks the eight sides in an installed game.
