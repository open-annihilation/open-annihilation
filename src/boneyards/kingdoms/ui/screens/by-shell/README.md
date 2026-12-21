# War Room update and login consoles

The first two consoles of a War Room visit, as one dialogue of the game's
multiplayer screens (`ShellDialogue`, a `WarRoomDialogue`).

- The update console plays the shared placeholder pass
  (`oa/boneyards/screens/update_pass.hpp`). Its list fills with Kingdoms' own
  lines while the progress bar rises; the bar is painted through
  `panel::progress_fill`, which draws it with the toolkit's progress routine.
  When the pass ends the login console opens.
- The login console works over the shared login model
  (`oa/boneyards/screens/login.hpp`). The name and password are typed in the
  installed entries, the password shown as asterisks (`masked`). The server
  list holds the master server baked into the build. Okay logs in with what
  was typed; the session's reports go to the status list, broken into rows as
  Kingdoms' own lists break them (`append_list_rows`). A refused password
  shows the original's lines and the reset address.
- Register goes to the registration console the login model is given. Until
  that console is attached, Register opens nothing.

The War Room session (`src/boneyards/kingdoms/warroom`) opens the dialogue,
plays one frame of the pass per game frame, passes it the login reports and
puts it in front of the War Room console. It keeps the name and BetaLoginUX
of the last login.

Target `oa-boneyards-kingdoms-ui-screens-by-shell`, header
`oa/boneyards/kingdoms_ui_screens_by_shell.hpp`, namespace
`oa::boneyards::kingdoms_ui_screens_by_shell`.

Tests: `boneyards-kingdoms-ui-screens-by-shell` (the rows, the recorded list
cases, the pass and its bar, a login the test answers) and
`kingdoms-ui-screens-by-shell-data` (both consoles on the installed screens:
every control, typing, masking, the server list and the saved name).
