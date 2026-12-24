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

`ui_fill_leaderboard` shows the leader board while the scorecard switch is on
outside single player and hides it otherwise. It places the board 128 pixels in
from the right edge, below the game clock when the clock is shown, captions the
headers, and fills one row group per listed player: side logo in the player's
colour, name (bracketed for a player out of play), kills, losses and score.
`ui_announce_score_leader` lists the players by score, highest first, and
announces a new leader with HAS_TAKEN_THE_LEAD. `LeaderBoardHooks` supplies the
players, translations, pictures and the message list.
`kingdoms-ui-ingame-menus-leaderboard` checks the listing and the announcement
against cases recorded from the game.

`ui_bind_alliance_toggles` fills the diplomacy rows, one numbered group per
other player in play (at most eight; groups up to 6 past them are hidden): the
side logo, the name, Chat from the console's recipients, the team, and the
AutoShareMana and ShareMapAndLOS boxes from the local player's share and sight
rows. Chat is greyed for a watcher; the sharing boxes are greyed for a watcher,
a player the local player is not allied with, or while either setup is marked
open, which also greys ShareUnits. `ui_count_listed_players` gives the count
the dialog keeps. `AllianceHooks` supplies player information and pictures.

`ui_bind_watcher_row` fills the host's Control box in the same way, one group
per seated player who is not a host, with an empty boot queue.
`ui_reset_diplomacy_for_players` and `ui_reset_control_for_players` run on every
pass while their box is open. When the number of listed players has changed they
fill the rows again and open a notice that says so. The application
shows Diplomacy, Control and Game Information itself: `MenuHooks::open_diplomacy`,
`open_control` and `open_information` take the button's place, and a null hook
opens the box here.

`ui_prepare_save_load_list` uses a campaign subdirectory in single player.
`ui_refresh_save_load_list` fills the list, labels and radar in order. An
empty list clears the labels and hides the radar. Selection zero is the first
file. The shared saved-game bank reads only Summary. The radar requires two
dimensions and enough 16-bit samples in the blob. `ui_commit_save_name`
handles selection, deletion, saving, loading and cancellation.

The battle owner still needs to bind the HUD command and desktop actions,
campaign text, screen templates, file list
and save operations. An unset required call stops with its name.
`kingdoms-ui-ingame-menus` checks the screens with an in-memory desktop,
settings, button notifications, save banks and image handlers.

## Battle actions

`menu_actions.hpp` declares thirteen actions. `ui_build_ingame_menu` sets up the
battle desktop and its controls, loads build pictures and can warm the F2 and
exit panels. `ui_lookup_ingame_dialogs` checks for game information, diplomacy
and both save and load dialogs before opening F2. The diplomacy and control
handlers walk the match's ten seats in order, with at most eight displayed
rows. A missing group ends the scan. The watch prompt changes sight and
mapping or sends the new player setup.

The caller supplies the console, the match, the frontend screen owners and
the widget store. `ActionHooks` lists the HUD, visibility, sharing and message
services the caller must bind. The player setup sender still has no body.
The GUI owner detaches a temporary dialog before freeing it.

`kingdoms-ui-ingame-menus-02` checks the desktop and dialogs, the seat
choices and prompt queue, display restoration, numeric punctuation and
boolean labels. It also checks save names. A final backslash stays in the
name and fails the character check. Only the first 515 bytes are checked.
