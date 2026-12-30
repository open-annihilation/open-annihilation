# Playback menu

The menu shown over a battle while a recording plays, started by `--play-demo` or by Watch in the Library.

Target `oa-kingdoms-ui-screens-hud`, header `oa/kingdoms/ui/screens_hud.hpp`, namespace `oa::kingdoms::ui::screens_hud`.

F1, the installed battle menu key, Start, or Escape with nothing left to cancel loads `f2menumultiplayer` and prepares it: Diplomacy and Control cannot be pressed and Exit reads Stop watching. The battle draws that menu, with the same Settings icon as the other pause menus. Resume returns to the battle. Exit leaves the recording. It returns to the recording in the Library when Watch started it, and otherwise to the main menu. Options and Game Information use the battle's own panels and return here.

The application plays the recording ([session demo](../../../session/demo/README.md)). Panel scaling, touch controls and the pad HUD are not part of this menu.

The test `kingdoms-ui-screens-hud` checks the menu and the screens a battle leads to. `kingdoms-ui-screens-hud-data` also reads the installed pause menu and battle desktops.
