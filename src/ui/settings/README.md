# Kingdoms' side of Settings

What Settings needs to know of TA: Kingdoms, with no SDL. The dialog itself,
the Library, notices and questions are the [OA layer](../oa-layer/README.md)'s
over both games, and Kingdoms hosts them in
[src/kingdoms/app](../../kingdoms/app/README.md)
(`src/kingdoms/app/src/runtime_game_surface.cpp`).

The services, the rows and the buttons a menu wears (`GameServices`,
`press_game`, `open_menu`) are
[src/ui/game-switch](../game-switch/README.md).

## The pages

The two pages Kingdoms adds, Games and Mods (`KingdomsPages`), live in
[src/kingdoms/ui/settings](../../kingdoms/ui/settings/README.md)
(`oa/kingdoms/ui/settings/pages.hpp`). The game builds them and hands them to
the layer (`GameSurface::registered_pages`). Every row has a name and a hint, as the
engine's own rows do, and a row that does something has a button; a folder is
a row's hint, never its name. What System already opens (Saves, Screenshots
and Mods) is not repeated. The Rules row is the only choice they hold, with the
chosen mod's details as its hint, and OK stores that mod's folder. A button leaves a `PageRequest`, which
the game carries out.

## The settings in effect

Both games read and write the settings in the profile they share with
`engine_settings::read_settings` and `write_settings`, and store what OK
keeps through the same servers (`oa/app/shell/settings_services.hpp`). Each
setting has one key, the unit limit among them. The path search limit,
Enhanced Mode, Hardware cursor and Developer's settings are each game's own,
and Kingdoms keeps them under `own_key_prefix`,
`open-annihilation.kingdoms.`, beside the folder of its mod. Use modern fonts
for game text is the other game's: Kingdoms reads it as On, so Interface size
has 150%, and never writes it. `read_profile_settings`
(`oa/ui/settings/profile.hpp`) reads them with Kingdoms' own defaults for the
Screen size and the Look.

`active_settings` returns the settings in effect to the running game. Its
rooms read the unit limit from it. They are the shell's
(`GameServices::settings`), which the game keeps in step with what it stores.
`change_setting` (`oa/app/shell/settings_store.hpp`) stores one a key or a page
of the game's own changed.

`move_old_profile_settings` moves what earlier versions kept apart, and the
shell calls it once as it starts. It also moves the size Kingdoms' own
options page used to keep to the key both games share,
`open-annihilation.screen-size`.

Kingdoms offers three renderers (`profile_renderers`): Software,
Hardware 2D and Full 3D. `starting_renderer` picks the one a start draws
with when the command line names none.

`oa/ui/settings/settings.hpp` holds the choices the window follows
(`MenuDisplay`), and what the game tells its pages (`GameDetails`): the
installation's facts, the mods it offers and the language of its voices.
