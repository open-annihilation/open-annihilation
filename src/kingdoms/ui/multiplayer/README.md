# Kingdoms multiplayer texts and marks

Target `oa-kingdoms-ui-multiplayer`, header `oa/kingdoms/ui/multiplayer.hpp`, namespace `oa::kingdoms::ui::multiplayer`. The screens are in [screens/multiplayer](../screens/multiplayer/README.md).

The host form takes a player name, a battle name and a password from the command line when they were given. A name that was not given keeps the saved text. A player's name longer than 16 characters is refused, and so is a battle name or a password longer than 15; the refusal does not repeat a password. The form's own fields and what it saves keep as many. `accept_host_texts` applies these limits, `keep_saved_host_texts` fills in the saved names, and `bind_host_command` gives the names to the form.

`next_team` gives the team a click changes to: 0 to 3, then 4 for no team, then 0 again. `recording_notice` is the room's answer to `.record`. `apply_game_password` puts a password's code in the host's player information, or clears it.

The test `kingdoms-ui-multiplayer` checks the names, the limits, the password and the teams.
