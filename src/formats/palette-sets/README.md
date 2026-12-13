# Palette tables that recolour Kingdoms pictures

Each palette keeps five tables. The blend table names, for every pair of colours, the colour nearest their average; a colour blended with itself stays that colour. The darkening ramp is thirty-two steps from black toward the palette. The brightening ramp is thirty-two steps from the palette toward white. The gray table names a gray stand-in for each colour, and the underwater table names a stand-in shifted toward blue.

`load_tables` copies those files. A missing file leaves that table empty. A file of any other size is rejected and nothing is copied. `palette_from_picture` reads the 256 colours at the end of a version-5 picture, and `build_tables` builds the five tables from those colours. The fourth byte of each colour is ignored.

Target `oa-formats-palette-sets`, header `oa/formats/palette_sets.hpp`, namespace `oa::formats::palette_sets`.

Seven installed palettes (`arabipal`, `colorlogos`, `fx`, `oldfx`, `tarbipal`, `verbipal`, `zonbipal`) ship table files that a fresh build from the picture the install resolves does not reproduce. `aid_textures` has tables and no picture. The test `kingdoms-palette-sets-data` loads all forty-one sets from the Kingdoms installation and checks the builds against those files.
