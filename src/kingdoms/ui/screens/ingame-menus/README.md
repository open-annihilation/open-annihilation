# Menus opened during a Kingdoms battle

The application passes the current match's `ingame_menus::Menus` to
`Launch::battle_menus` for the duration of the run. F2 or Start opens the
[battle desktop's dialog](../../ingame-menus/README.md). The mission selects
single player, skirmish or multiplayer. On release the installed button's
name identifies its source in the active desktop dialog. The desktop's
Control state also governs drawing and input on the multiplayer panel.
Only an occupied host seat without a control restriction can use Control.

The game cancels any pending command and holds the HUD until F2 closes.
The following services belong to the match that supplies the desktop.

- Game Information opens the campaign's briefing with `DialogHooks::open_briefing`
  when the mission has one. Otherwise it shows the game settings.
- Load and Save call the saved-game chooser through `MenuHooks::choose_save`
  with 1 for Load and 0 for Save. With a profile in `Launch::saves`, the
  native battle desktop opens the [saved-game chooser](../loadsave/README.md)
  and delivers the selected request to that session. The active mission
  determines the mode. Dismissal leaves F2 holding the HUD. The campaign
  can save the running chapter and load the book and chapter named in a save.
- Options asks the host for the game's Options dialog with
  `MenuHooks::open_options`, or uses the match's supplied options root and
  page services. Multiplayer uses
  the alliance and watcher services for Diplomacy and Control.
- Resume closes F2 and calls the match's resume handler. Restart sets the
  restart byte. Returning to the main menu restores the display and lets
  the frontend select the menu or the online session's destination.
- Exit Program asks for confirmation. No and Escape keep both dialogs and
  the match intact. Yes dismisses the current mission and delivers the
  deferred exit click once. The frontend leaves the system.

The OA icon at the panel's bottom left, across from Resume, opens Settings. Ctrl+comma or Command+comma
opens Settings on any F2 or exit panel. Match restrictions stay in effect
and multiplayer keeps running. Closing Settings returns to the same panel.

The native desktop opens the installed F2 panel with F1 or Start. F2 follows
the installed key table, which binds it to the briefing.
It centres the panel in the play area and the Settings icon moves with
it. The HUD keeps its selection and restores the previous pause state.
Exit opens the installed exit panel. The native desktop defers the system
exit click until Yes. No and Escape discard that click, keeping the exit
panel and HUD hold. Restart and Exit Battle use the active session's map,
chapter or room. The game binds Options, Game Information, Diplomacy and
Control itself, and Load and Save for chapters and skirmishes. A network
battle cannot be saved. A caller can replace these menus with
`Launch::live_menus`. It receives the live game, rules and mission kind.
While F2 is open the shell keeps the loaded battle, covers its last frame
and stops stepping it. Resume restores the same match. With no battle on, F2 opens
nothing. An input script's `battle_menu_preview` lets the main menu show the
installed panels, and the pointer selects one only in that mode.
A preview cannot resume, restart or surrender a battle.

`kingdoms-ui-screens-ingame-menus` checks the binding and Settings.
`kingdoms-ui-screens-ingame-menus-data` drives the installed controls through
the headless application with and without a match. It checks the desktop
holds, callbacks, game flags and frontend destinations.
