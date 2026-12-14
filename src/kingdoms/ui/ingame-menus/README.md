# Menus opened during a Kingdoms battle

Target `oa-kingdoms-ui-ingame-menus`, header `oa/kingdoms/ui/ingame_menus.hpp`, namespace `oa::kingdoms::ui::ingame_menus`.

`ui_open_f2_menu` chooses the single-player, skirmish or multiplayer screen from
the mission. Only an occupied host seat with unrestricted control keeps the
Control button active. `ui_bind_pause_menu` routes clicks. Dialogs share the
frontend's open counts and the desktop's window store. The owner keeps one
`Menus` for the battle. It supplies the desktop, screen and file services,
the live `KingdomsGame` and `KingdomsMatchSettings`, and the method references
also used by the closing handlers.

`ui_open_game_information` pauses the battle outside the handoff phase. A
mission with a briefing starts on that page in single player or in multiplayer
with map scripts enabled. The settings page builds each row from the same
hidden template. Single player omits monarch and starting position rules.

`ui_prepare_save_load_list` uses a campaign subdirectory in single player.
`ui_refresh_save_load_list` fills the list, labels and radar in order. An
empty list clears the labels and hides the radar. Selection zero is the first
file. The shared saved-game bank reads only Summary. The radar requires two
dimensions and enough 16-bit samples in the blob. `ui_commit_save_name`
handles selection, deletion, saving, loading and cancellation.

The battle owner still needs to bind the HUD command and desktop actions,
campaign text, diplomacy and watcher controls, screen templates, file list
and save operations. An unset required call stops with its name.
`kingdoms-ui-ingame-menus` checks the screens with an in-memory desktop,
settings, button notifications, save banks and image handlers.
