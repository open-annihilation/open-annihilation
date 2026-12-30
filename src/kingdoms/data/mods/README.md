# Which mods a Kingdoms game accepts

Kingdoms Settings lists No Mod, the mods the Library installed and each
profile a player placed in Kingdoms' own Mods folder. The engine holds no
list of mods. Target `oa-kingdoms-data-mods`,
header `oa/kingdoms/data/mods.hpp`, namespace `oa::kingdoms::data::mods`.

`publish_installed` reads those folders' `oamod.yaml` files and remembers
the rows. It is called from `src/kingdoms/app/src/runtime.cpp` (`list_mods`),
when the game starts and each time Settings opens, which gives the rows to
Settings (`GameDetails::mods`). A profile the loader refuses is left out. The engine does not write `oamod.yaml`.

The row in Settings is only a choice on that screen. OK stores the folder
in `open-annihilation.kingdoms.mod-directory`, the preference the Kingdoms
start already reads. No Mod clears it.

`kingdoms-data-mods` resolves two profiles, one that names an archive and
one that changes no simulation data, and walks the Mods list.
`native-kingdoms-mod-archives` plays a skirmish on Abnar's Terrace from
the executable with an archive of each kind beside its profile, and refuses
the unit profile once that archive is removed. What the player does is
[docs/mods/kingdoms.md](../../../../docs/mods/kingdoms.md).
