# Kingdoms' side of Settings

What Settings needs to know of TA: Kingdoms, with no SDL. The dialog itself,
the Library, notices and questions are the [OA layer](../oa-layer/README.md)'s
over both games, and Kingdoms hosts them in
[src/kingdoms/app](../../kingdoms/app/README.md)
(`src/kingdoms/app/src/runtime_game_surface.cpp`).

The hooks, the rows and the buttons a menu wears (`SwitchHooks`,
`current_games`, `press_game`, `open_menu`) are
[src/ui/game-switch](../game-switch/README.md).

## The pages

`oa/ui/settings/pages.hpp` makes the three pages Kingdoms adds to the engine's
own [settings dialog](../engine-settings/README.md#the-dialog): Games, Mods and
Common Tweaks (`KingdomsPages`). The game hands them to the layer
(`GameSurface::registered_pages`). Every row has a name and a hint, as the
engine's own rows do, and a row that does something has a button; a folder is
a row's hint, never its name. What System already opens (Saves, Screenshots
and Mods) is not repeated. The Rules row is the only choice they hold, with the
chosen mod's details as its hint, and OK stores that mod's folder. A button leaves a `PageRequest`, which
the game carries out.

## The settings in effect

`oa/ui/settings/profile.hpp` reads and writes the settings in the profile
both games share. Each has one key, the unit limit among them. The path
search limit, Enhanced Mode and Developer's settings are each game's own, and
Kingdoms keeps them under `open-annihilation.kingdoms.`, beside the folder of
its mod. Use modern fonts for game text is the other game's: Kingdoms reads it
as On, so Interface size has 150%, and never writes it. `current_settings` returns the settings in effect to the running
game. Its rooms read the unit limit from it. It is the shell's, with the
window's choice and the Screen size the player chose
(`oa/app/shell/settings_store.hpp`), and reads through `active_settings`
here.
`move_old_kingdoms_settings` moves what earlier versions kept apart, and the
shell calls it once as it starts. It also moves the size Kingdoms' own
options page used to keep to the key both games share,
`open-annihilation.screen-size`.

Kingdoms offers three renderers (`kingdoms_renderers`): Software,
Hardware 2D and Full 3D. `starting_renderer` picks the one a start draws
with when the command line names none.

`oa/ui/settings/settings.hpp` holds the choices the window follows
(`MenuDisplay`), the language and mod hooks, and the installation's facts the
Games page shows (`GameDetails`).
