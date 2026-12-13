# The Kingdoms screen shell

The first screen Kingdoms opens: the main menu.

Target `oa-kingdoms-ui-shell`, header `oa/kingdoms/ui/shell.hpp`, namespace `oa::kingdoms::ui::shell`.

`main_menu_resource` is `guis/mainmenu1.gui`. `open_screen` reads a parsed screen. The main menu is the screen named MainMenu, then Version, PlayComputer, PlayStory, Options, PlayPlayer, HelpText, Exit and Credits, in that order and no others. `write_menu` writes `main menu` and those names. The menu is not drawn, and its buttons do not open another screen.

The test `kingdoms-ui-shell` checks a screen built in the test. The test `kingdoms-ui-shell-data` checks the screen in an installation when `OA_KINGDOMS_GAME_DIR` names one, and a screen built in the test when it does not.
