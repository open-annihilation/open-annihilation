# Choosing a game

The first choice uses the neutral kit tones. Menu medallions use their
game’s tones and have hit targets at least 44 points on a side.

The Kingdoms overlay hosts the shared [Library](../library/README.md)
on Games. Both menu hosts read the same four rows and route presses to
the same shell hooks. The shell owns the download and starts a selected
game after the previous one closes.

See [Games](../../../docs/library.md#games) for the controls.

## Settings

The overlay hosts the engine's own
[settings dialog](../engine-settings/README.md#the-dialog), opened the same
way from every menu. Kingdoms adds three registered pages to it, Games, Mods
and Common Tweaks (`src/settings_dialog.cpp`). The Mods row is the only
choice they hold. Everything else is the dialog's.

`oa/ui/settings/profile.hpp` reads and writes the settings in the profile
both games share. Each has one key. The engine limits and Developer's
settings are each game's own, and Kingdoms keeps them under
`open-annihilation.kingdoms.`, beside the folder of its mod.
`move_old_kingdoms_settings` moves what earlier versions kept apart, and the
shell calls it once as it starts.

The tests click the dialog's controls by name with
`oa/test/overlay_pointer.hpp`.
