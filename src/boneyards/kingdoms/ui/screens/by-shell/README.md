# War Room update, login and registration consoles

The first consoles of a War Room visit, as one dialogue of the game's
multiplayer screens (`ShellDialogue`, a `WarRoomDialogue`).

- The update console shows six of the archives checked at entry, with their
  names and sizes in bytes. The shared pass (`oa/boneyards/screens/update_pass.hpp`)
  fills the list and the bar over 45 frames, then holds both for 15 frames
  before login opens. The bar uses the toolkit through `panel::progress_fill`.
  The console needs no further file reads or downloads.
- The login console works over the shared login model
  (`oa/boneyards/screens/login.hpp`). The name and password are typed in the
  installed entries, the password shown as asterisks (`masked`). The server
  list holds the session's own servers (`list_servers`), the selected one or
  else the first chosen; a click on a row chooses another. A server that
  answers may send a new list, so the list is read again when a login ends.
  The welcome names the Register button, which the
  game's own sentence leaves out. Okay logs in to the chosen server with what
  was typed; the session's reports go to the status list, broken into rows as
  Kingdoms' own lists break them (`append_list_rows`). An installed language
  pack's lines are given whole, and the list breaks them where the letters
  reach its edge, the indent of the further rows counted. A refused password
  shows the game's own lines and the reset address. The help line says why a
  control is grey: Guest Login and its words name Register, and Okay names
  what is still to be typed or the login on its way.
- Register opens the web registration console (`oa_by_register`) over the
  login console: the address of Core Prime's registration page and its QR
  code. Okay opens the page in the player's browser through the shared opener
  (`oa/app/shell/web_address.hpp`). A machine that cannot open one, as a Steam
  Deck in Game Mode, gets the console without Okay (`oa_by_register_deck`).
  Cancel and Escape go back to the login console, which keeps what was typed.
- IN-GAME FORM shows only with BetaLoginUX and opens the registration form
  (`byregisterconsole`): name, password and e-mail address, and no key of the
  disc. It works over the shared form model
  (`oa/boneyards/screens/registration.hpp`), which says what is wrong with
  the form. No server takes registrations from the game yet, so a form that
  passes gets that answer and the page's address, and nothing is sent.

The panels of the registration consoles are ours (`gui/`). They name only art,
fonts and sounds the game installs, and are built into the program. The note
about the player's details is read from the installed form.

`OA_KINGDOMS_REGISTRATION_URL` is the address of the page. The build draws the
code from it with `tools/boneyards/build_coreprime_ccx.py --kingdoms-code`, so
that the code, the caption and what Okay opens are one address.

The War Room session (`src/boneyards/kingdoms/warroom`) opens the dialogue,
plays one frame of the pass per game frame, passes it the login reports and
puts it in front of the War Room console. It keeps the name and BetaLoginUX
of the last login.

Target `oa-boneyards-kingdoms-ui-screens-by-shell`, header
`oa/boneyards/kingdoms_ui_screens_by_shell.hpp`, namespace
`oa::boneyards::kingdoms_ui_screens_by_shell`.

Tests: `boneyards-kingdoms-ui-screens-by-shell` (the rows, the stored list
cases, the pass and its bar, a login the test answers, the stored form cases
and the registration consoles over a browser the test plays) and
`kingdoms-ui-screens-by-shell-data` (every console on the installed screens:
every control, typing, masking, the server list, the saved name, captions
that fit their boxes, and in each installed language a welcome that names the
Register button and rows that end before the scroll bars).
