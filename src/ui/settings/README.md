# Choosing a game

The first choice uses the neutral kit tones. The buttons on the
menus are the shared menu icon buttons (`kit::draw_menu_icon_button`), at the
places of `engine_settings::menu_places`, and have hit targets at least 44
points on a side. `draw_game_switch` draws the one that starts the other game.
The host hands the icons over with `MarkIcons`, since this module cannot reach
the files embedded in the program.

The Kingdoms overlay hosts the shared [Library](../library/README.md)
on Games. Both menu hosts read the same four rows and route presses to
the same shell hooks. The shell owns the download and starts a selected
game after the previous one closes. The hooks, the rows and the buttons a
menu wears (`SwitchHooks`, `current_games`, `press_game`, `open_menu`) are
[src/ui/game-switch](../game-switch/README.md), which a build without the
platform layer links too.

See [Games](../../../docs/library.md#games) for the controls.

## The welcome tour

`Overlay::open_tour` shows the online features and buttons steps of
[the first-run setup](../first-run/README.md) over the main menu
(`src/tour.cpp`). The host says where the menu shows (`TourPlace`), and the
overlay puts the spotlight on its own Library and Settings buttons there. On
the buttons step the host draws the menu with `Overlay::draw_marks`, and the
step dims the menu around them itself (`Overlay::tour_over_menu`). The host
stores the player's answers (`Overlay::take_tour_answer`) and decides when the
tour shows. Total Annihilation's menu hosts the same module itself.

## Settings

The overlay hosts the engine's own
[settings dialog](../engine-settings/README.md#the-dialog), opened the same
way from every menu. Kingdoms adds three registered pages to it, Games, Mods
and Common Tweaks (`src/settings_dialog.cpp`). The Mods row is the only
choice they hold. Everything else is the dialog's.

`oa/ui/settings/profile.hpp` reads and writes the settings in the profile
both games share. Each has one key, the unit limit among them. The path
search limit, Enhanced Mode and Developer's settings are each game's own, and
Kingdoms keeps them under `open-annihilation.kingdoms.`, beside the folder of
its mod. `current_settings` returns the settings in effect to the running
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

The host tells the overlay the sizes its display offers, the window's own
size and how the renderer in use came about (`Overlay::window`,
`Overlay::acceleration`), which the Graphics page shows. A size accepted
with OK is stored for both games and handed to the host once
(`Overlay::take_screen_size`). `game_switch::SwitchHooks::remember_window` keeps the
window's place for the next start and for the other game.

With `OA_NOTE_LIBRARY` set to 1 the overlay prints each dialog it places:
its controls, their values, the parts of a strip and the lines of text.

The tests click the dialog's controls by name with
`oa/test/overlay_pointer.hpp`.
