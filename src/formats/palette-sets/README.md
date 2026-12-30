# Palette tables that recolour Kingdoms pictures

Each palette keeps five tables. The blend table names, for every pair of colours, the colour nearest their average; a colour blended with itself stays that colour. The darkening ramp is thirty-two steps from black toward the palette. The brightening ramp is thirty-two steps from the palette toward white. The gray table names a gray stand-in for each colour, and the underwater table names a stand-in shifted toward blue.

`load_tables` copies those files. A missing file leaves that table empty. A file of any other size is rejected and nothing is copied. `palette_from_picture` reads the 256 colours at the end of a version-5 picture. The fourth byte of each colour is ignored.

Target `oa-formats-palette-sets`, header `oa/formats/palette_sets.hpp`, namespace `oa::formats::palette_sets`.

Kingdoms never works a table out from the colours: it uses the table files as they are. Do not rebuild one. Seven installed palettes (`arabipal`, `colorlogos`, `fx`, `oldfx`, `tarbipal`, `verbipal`, `zonbipal`) have table files that do not follow from the colours of their picture. `aid_textures` has tables and no picture. The test `kingdoms-palette-sets-data` loads all forty-one sets from the Kingdoms installation, compares every loaded table with its file and reads the colours of every picture.
