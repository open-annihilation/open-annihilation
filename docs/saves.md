# Saves, recordings and films

A saved game is still the same file an older build reads. Beside it, and
beside a recording, Open Annihilation writes a short note named with
`.oa-content` on the end of the file's name. A film's note is `oa-content.txt`
in the film's folder. The note names the base game, the expansions that
change the rules, and the mod's name. Music is not in the note.

A file from before this note has no note. It loads as it does today.

Loading a save whose note names a base game, or a rule-changing expansion,
that is off shows **This save needs other content**. The question compares
the save with the game as it is now. **Turn on and load** turns on what the
save needs, leaves every other expansion as it is, restarts the game's files
and then loads the save. Choosing another base game clears the mod, as
choosing a base game does. **Cancel** leaves the save unopened.

A recording opened with `--play-demo` asks the same question and, on **Turn
on and load**, plays that recording after the restart. A recording whose
note does not match, opened where the question is not shown, is refused with
the same sentence. A film keeps the note and does not ask on its own: nothing
loads a film as a game.

Saved games stay in `Saves/<mod>/`, and recordings and films stay in their
own folders for that mod. The lists that **Save List** in the battle room's
Unit Restrictions writes lie beside the saved games as `.LST` files, which the
original game reads and writes too. A network game's recording is a `.oademo` replay or
the game recorder's `.tad`, and the note is written beside either one, also
for a recording a crash cut short that the next start finished
([Replays](replays.md#recording-a-game)). No recording holds a player's
network address.

A save or a recording made with mutators keeps those mutators, and so does
a campaign save. Loading it needs the same ones. When one is missing, the
game names it. [Playing with mutators](playing-with-mutators.md) says what
the note holds and what the refusal reads. A recording of a mod with more
weapon types or more sides is in
[Mods with more weapon types or sides](#mods-with-more-weapon-types-or-sides).

A save keeps each computer seat's brain as well: the id, the version, the
level and the options. The note beside the save, and beside a recording,
names each brain after the mutators, with the player and the id, then the
version, the level's name and the brain's name. A recording keeps that
text and does not run the brain when it is played back. Loading a save
whose brain is not installed asks "Load with the built-in player?"
**LOAD WITH THE BUILT-IN PLAYER** takes those seats from the units as
they stand. [Playing with brains](playing-with-brains.md#saves-and-recordings)
quotes the question.

## What a saved game keeps

A saved game keeps what a 3.1c saved game keeps. When Factory Repeat is on,
Open Annihilation's own part of the save also keeps one byte for each unit
slot: whether that factory repeats, whether production is paused, and
whether a paused factory with an empty queue was left open. The unit record
a 3.1c save writes is unchanged. With the hack off a save adds nothing, and
a save from before this loads with both off.

When Metal Maker Auto Stop is on, that part also keeps one byte for each unit
slot and each player: which metal makers are resting, and whose store was
full.

The groups made with Ctrl and a digit are among them, in both games. A unit is
in one group at a time, and its record in the save holds that group's number,
so the group's key selects the same units after loading, and the number under
their health bars is the same. A unit that died leaves its group, and a new
unit starts in none. In TA: Kingdoms a group that moves in formation comes back
as one. The number is part of the original games' own unit record, so keeping
the groups adds nothing to the file.

Shots in flight are not
among them, as in 3.1c: shells, rockets, beams and missiles are gone when
the game loads. A stockpiled round that is still in flight, a nuclear
missile or an anti-nuke missile, is written back into its weapon's
stockpile, up to 200. After loading, the silo holds the round and can
launch it again. The missile does not land. A save made with nothing of
the kind in flight is the same file 3.1c writes.

A saved game played with Enhanced Mode also keeps that choice: the revision
and the features, and the first engine release that plays them. A save with
the mode off keeps no such record, and a save that has none loads as Off.
Loading does not change the setting for the next new game. A revision or a
feature this build does not play is refused, and the refusal names the
release the save stored when it stored one: "This game needs Open
Annihilation {version} or later."
[Enhanced Mode](enhanced-mode.md#saved-and-recorded-games) has the account.

## Repairs in games from 0.8.6 or earlier

From 0.8.7 a repair costs the unit doing the repairing, as in 3.1c. A
repair pad pays for the aircraft on it, and a builder pays for the unit it
repairs, an ally's unit included, so the bottom bar shows the energy on the
pad or the builder. Open Annihilation 0.8.6 and earlier charged the unit
being repaired.

A save made with 0.8.6 or earlier while a unit was being repaired still
loads, but the game goes on from it a little differently from the way the
older version played it. A recording of such a game, with a repair in it,
may not play back exactly as it was played. Saves and recordings with no
repair in them are not affected.

## Mods with more weapon types or sides

A game played under a mod that numbers more weapon types, or loads more
sides, saves and loads like any other game, and only under that mod.

Its recording keeps the mod's two limits. It plays back only under a mod
with the same weapon types and the same sides. Under any other it says
"This recording needs a mod with {n} weapon types and {m} sides."

A recording made without those limits (one from 3.1c, or one Open
Annihilation made of a game under 3.1c's limits) does not play under a mod
that raises either. It says "This recording was made with 256 weapon types
and five sides. The mod you are playing has more."

Other replayers stop at the first of Open Annihilation's wide weapon records.
