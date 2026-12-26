# Remembering a setup's mutators

Both games keep a setup's last set as a canonical loadout in preferences.
`Sentinel` reads and writes the small crash record beside that file.
The game writes the record before starting with mutators and clears it
when the start fails normally or the match ends. The next run consumes a
leftover once. Only a record naming a setup offers to forget that set.
Neither answer changes the packages on disk.

`stops_of` pairs each failure with the manifest of the mutator that failed.
The picker supplies the words and buttons. Back leaves the selection alone.
A retry omits the named failures and their dependants, keeping the order
and options of the other mutators.

`app-mutators-memory` checks the preferences and crash files in scratch
folders. `native-mutator-prompts` checks the two questions in the game.
