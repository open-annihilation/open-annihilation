# Playback menu

The menu shown over a battle while `--play-demo` is playing a recording.

Target `oa-kingdoms-ui-screens-hud`, header `oa/kingdoms/ui/screens_hud.hpp`, namespace `oa::kingdoms::ui::screens_hud`.

F1, the installed battle menu key, or Start loads `f2menumultiplayer` and prepares it: Diplomacy and Control cannot be pressed and Exit reads Stop watching. The battle draws that menu, with the same Settings icon as the other pause menus. Resume returns to the battle. Exit leaves the recording and opens the main menu. Options and Game Information use the battle's own panels and return here.

The recording itself is not played yet: the battle runs live, and the start says so. Panel scaling, touch controls and the pad HUD are not part of this menu.

The test `kingdoms-ui-screens-hud` checks the menu against the recorded destinations. `kingdoms-ui-screens-hud-data` also reads the installed pause menu and battle desktops.
