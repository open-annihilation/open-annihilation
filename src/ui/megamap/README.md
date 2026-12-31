# Megamap

`oa-ui-megamap` (`oa/ui/megamap.hpp`) holds the parts of
[ui.megamap](../../../docs/mods/standard-hacks/ui.megamap.md) that read no
game's records: where the map lies in the battlefield's rectangle and back,
the terrain and feature pictures shrunk to the palette, the icon file and its
colours, the ground point under a pixel, the path dots and the footprints of
buildings.

Each game brings its map's pixels, its ground heights and its units, and keeps
the choice of what is drawn: Total Annihilation in
`oa/ui/hud/megamap.hpp`, Kingdoms in `oa/kingdoms/ui/hud/megamap.hpp`.
