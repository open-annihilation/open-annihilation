# Kingdoms mods

Kingdoms has its own Mods list in Settings. It is not Total Annihilation's
list. **No Mod** plays the installation as 4.0BB does.

The list is the profiles in two folders: the **Mods** folder of your Open
Annihilation folder, where [the Library](../library.md#downloads-in-kingdoms)
installs mods, and the **Mods** folder inside **Kingdoms** there, where you
can place your own. **Open Mods folder** opens the second. Each profile is a
folder that holds `oamod.yaml`. A profile the loader cannot read, or one for
Total Annihilation, is left off the list. The engine does not change a
profile you placed. The list is read each time Settings opens.

When both folders hold a mod with the same id, one row shows: the copy being
played, or else the Library's.

Choosing a row and pressing OK stores that folder. The next start plays it.
No Mod clears the stored folder. A start that passes `--mod` or `--mod-dir`
keeps that choice for the run. Use `--base-game` to play without the stored
mod for one run. The Library explains the command-line choice and disables
Play now and Switch off. The next ordinary start uses the stored mod again.

The stored key is `open-annihilation.kingdoms.mod-directory`, the same key
the Library uses for a Kingdoms mod folder. Settings does not keep a second
choice.

A profile names the base `tak-30bb`. The profile format is the
[OAMOD standard](oamod-standard.md). Files in the profile's folder, including
an archive beside `oamod.yaml`, layer over 4.0BB.

`layout.installation-archives` names archives mounted with the installation,
and a name there is not also mounted with its group. A named archive that
is missing, or that cannot be opened, stops the start. The message names
the archive. The game does not play 4.0BB in its place.
