# Kingdoms options screens

`oa-kingdoms-ui-screens-options` exposes `Screen` in
`oa/kingdoms/ui/screens_options.hpp`. The main menu and the pause menus open
Options on Interface. The host supplies the installed assets, preferences,
display modes and any size chosen by dragging a window edge.

- Interface controls speed, scrolling, message timing, chat and mouse buttons.
  Over a battle, `follow_speed()` opens Game Speed at the battle's speed and
  tells the battle of each step.
- Music and Sound each have a volume slider. Sound also controls unit speech.
  A track press pages once. Its repeat delay continues if the next press is
  on an arrow. Releasing the arrow resets the delay.
- Visual uses the software page. Desktop and the window sizes offered by
  the display share a slider. A size outside that list reads Custom.
  The host says which sizes to offer and which one shows
  (`ScreenSizes`), and takes the player's choice from
  `chosen_size()` when the page closes with OK. Opening the page and
  pressing OK chooses nothing. The page's Defaults button is a choice too.
  Turning on the hardware cursor opens a localized OK/Cancel dialog.
  Enter leaves it open. Escape cancels the change.
- OK saves the working settings. Cancel discards them. Each Defaults button
  resets its own page. The host draws the returned controls in menu coordinates.
- A button, a tab or a slider's arrow makes the sounds its installed control
  names, also when Enter or Escape presses it. The host gives `on_sound` its
  player, which is told when such a key closes the screen: the original cuts
  that sound off unless the screen beneath names it too. A check box makes no
  sound.
- The F2 Game Information preview shows the profile's Game Settings in
  the interface language. It has no active match, map title or briefing.
  The battle menu supplies live match settings. The campaign supplies the
  current mission briefing.
- Settings, on its Controls page, opens an editable key bindings page.
  OK writes each changed key into the player's Keys.tdf, leaves every other
  line of that file, and closes the page. Enter writes only when a key
  changed. Cancel closes without writing. The page shows how to change a
  key, the command that is waiting, and the new binding. Function keys and
  Shift, Control and Alt combinations use the same binding codes as a battle.
- The installed Game Information shell has Briefing, Game Settings and OK.
  The help line names the column under the pointer on every line of the list.
  Without a briefing the Briefing button is dark and still shows its help.
  It has no Key Bindings selector. A shell that supplies the KeyBindings
  radio opens a read-only list. It uses the installed key file, language
  catalogue and font to display commands and wrap continuation lines.
  The navigation test supplies this radio only in a temporary shell.

`kingdoms-ui-screens-options` checks defaults. With the game installed,
`kingdoms-ui-screens-options-data` also exercises the controls, page changes,
scrolling, confirmation, saving and cancellation. The application checks open
the dialog from the menu and return to the same game screen.
