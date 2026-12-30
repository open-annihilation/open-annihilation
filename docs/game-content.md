# Game content

Open Annihilation knows four base games and eight expansions. A game uses one
base game. Total Annihilation's expansions add to Total Annihilation 3.1c
and are left out of its demo. The Iron Plague adds to Total Annihilation:
Kingdoms and is left out of the Kingdoms demo. A managed copy keeps every
bundle in its own folder, under the game's documents folder: `Games/<id>`
for a base game and `Expansions/<base>/<id>` for an expansion, using the
first base game that expansion extends. The names below are the names the
copy uses. An install may spell the same file in any case, or with `\`
between the parts; the copy writes these names.

## Total Annihilation 3.1c

Id `totala`. This is the base game.

- `rev31.gp3`: the 3.1 update (unit definitions, scripts and the screens
  they belong to).
- `totala1.hpi`: units, models, scripts, sounds, screens and fonts.
- `totala2.hpi`: the multiplayer maps and the front-end art.
- `Data/1.zrb`, `Data/2.zrb` and `Data/5.zrb`: the logo, the intro and the
  credits.

## The demo

Id `totala-demo`. Its only file is `TADemo.hpi`, unpacked from the free
1997 demo installer the game already recognises. The demo takes no
expansion. Nothing that needs 3.1c is offered while the demo is the base
game. On Single Player, Skirmish is greyed out: it takes no press and
its key does nothing. Load Game stays greyed and Any Mission stays
hidden. New Campaign, Options and Previous Menu stay available. The
full game leaves Skirmish available. When no side has a campaign (the
Campaign expansion is off, or a mod hides every campaign file with an
empty file of the same name), New Campaign is greyed and Any Mission
is hidden. The demo keeps New Campaign, whose screen there lists the
campaigns alone and starts at the first mission.

## Expansions

Each expansion has an id a mod can name. Run `oa-tool expansions` to list
the ids and file counts. The developer's two downloads keep their original
ids ending in `-units` and `-tilesets` so existing mods still work.

**Campaign** (`campaign`) needs 3.1c. It holds the Arm and Core campaigns
and their mission maps in `totala4.hpi`, and the two campaign endings in
`Data/3.zrb` and `Data/4.zrb`.

**Core Contingency** (`core-contingency`) needs the campaign. It holds
`ccdata.ccx` (its units), `ccmaps.ccx` (its maps) and `ccmiss.ccx` (its
campaigns).

**Battle Tactics** (`battle-tactics`) needs the campaign, and does not need
Core Contingency. It holds `btdata.ccx`, `btmaps.ccx` and `tactics1.hpi`
through `tactics8.hpi`.

**Music** (`music`) needs only 3.1c. It holds `music/0.mp3` through
`music/17.mp3`, the soundtrack. Turning it on plays that music. It does not
change units, maps or the rules, and a comparison of two games' rules
leaves it out.

`music/0.mp3` is the same recording as `music/9.mp3`. A source that has
one and not the other is copied as both. A soundtrack file the source
does not have at all, which the macOS installer does for `music/13.mp3`,
is left out and is not reported as a damaged file. The Music pill then
reads how many tracks that source held, such as "17 of 18 tracks". A
track that is there and does not match is still reported.

The **Units from the developer** expansion needs Core Contingency. It holds six
unit files, copied as `afark.ufo`, `aflea.ufo`, `ascarab.ufo`,
`cormabm.ufo`, `cornecro.ufo` and `corplas.ufo`: FARK, Flea, Scarab,
Hedgehog, Necro and Immolator. An install may spell those names with
capitals; the copy uses the names here.

The **Tilesets from the developer** expansion needs only 3.1c. It holds
`worlds.hpi`, the terrain sections a map editor builds a map from. The game
reads none of them, and a comparison of two games' rules leaves this
expansion out, so one player may have it and another not. It is copied when
the install has it.

Turning an expansion on also turns on everything it needs. When 3.1c is
already the base game, turning the campaign on also turns on Core
Contingency and Battle Tactics, which were waiting only on the campaign.
The developer's units stay off until Core Contingency is on. Music and the
tilesets stay as they were: each was waiting on 3.1c, not on the campaign.

Turning an expansion off also turns off every expansion that needs it.
Turning the campaign off turns off Core Contingency, Battle Tactics and
the developer's units. Music and the tilesets stay on, and so does any other
expansion that needs only 3.1c. Choosing the demo, or otherwise leaving
3.1c, turns off every expansion of 3.1c. One further expansion extends
3.1c and needs nothing else. The Library offers it with the others. Its
id, its name and the files it holds are in the
[expansion standard](expansions/oaexp-standard.md).

## Total Annihilation: Kingdoms

Id `kingdoms`. This is a base game of its own. It holds twelve data
archives: `boneyards.hpi`, `boneyards2.hpi`, `data.hpi`, `english.hpi`,
`Jersey.hpi`, `maps.hpi`, `meta.hpi`, `missions.hpi`, `sections.hpi`,
`terrain.hpi`, `V2Rocket.hpi` and `V3Rocket.hpi`. Beside them it holds the
loose map packages under `Maps/`, the music under `Music/`, the movies
under `Movies/`, `Startup.tdf`, `Keys.TDF`, the five code pages
`00000407.256`, `00000409.256`, `0000040a.256`, `0000040c.256` and
`00000410.256`, and `Kingdoms.key`, `kingdoms.esk`, `kingdoms.mmz` and
`KINGDOMS.ID`. Programs, manuals and a store patch are not files of the
bundle.

## The Iron Plague

Id `iron-plague`. It extends Kingdoms and needs no other expansion. It
holds `IPData.hpi`, `IPEnglish.hpi`, `IPMissions.hpi` and `IPSections.hpi`.
It is not offered while Kingdoms is not the base game.

## The Kingdoms demo

Id `kingdoms-demo`. Its only file is `demo.hpi`. Nothing adds to it.

## Only the bundle's own archives

From Open Annihilation's own copy, each base game and expansion mounts
only the archives this page lists for it, from its own folder. Any other
`.hpi`, `.ufo`, `.ccx` or `.gp3` file at the top of a bundle's folder is a
stray archive: it is not mounted, so it can neither add units nor take the
place of a listed archive of the same name. The log says so:
`open-annihilation: not mounting <path>: it is not one of the files of the
game or expansion in that folder`. Before 0.9.2 the folders were searched
as one, an expansion's folder before the base game's, so a `rev31.gp3` left
in an expansion's folder was mounted in place of the 3.1 update.

The check every start runs, and **Check again** in Game Content, names each
stray archive with its folder and its size: "rev31.gp3 in …, 3724679
bytes, is not a file of Battle Tactics. The game does not read it." A stray
archive counts as a file that differs: the content notice lists it, the
bundle's row says "rev31.gp3 is not one of its files", and the presence
record says the bundle differs from a known copy, as for a damaged file.
Game Content offers **Remove…** beside it, which asks once and moves the
file to the system's trash (on a phone or a tablet, which has no trash, it
is deleted), then checks the copy again.

Kingdoms' copy is checked in the same way, on a thread of its own while its
main menu is up, and the same content notice tells of files that differ. It
also names an archive of the game that is gone, and any other file the copy
was given that is gone. What was read is kept in `Kingdoms/.oa-content`, so a
later start reads again only a file whose size or time has changed.

A mod, a map pack, a mutator and the Boneyards keep their own ways of
adding files. A mod folder layered over the game mounts every archive it
holds, as before, and may replace the base game's archives on purpose.

A game folder that is not Open Annihilation's own copy, an older setup
pointing at a Total Annihilation folder or one named with `--game-dir`,
still mounts what Total Annihilation itself would mount there. What is
known there is read from the bundle hashes: an archive at the folder's top
whose name this page lists must be that file, at its size and with a
SHA-256 the game knows, and any other archive is a stray. Nothing offline,
in a skirmish or in a casual battle room is refused for it. Entering the
Boneyards is: such a folder is checked when a player enters, and the way
back is to copy the game into Open Annihilation's own copy. A GOG install
holds extra maps (`Cometctr.ufo`, `Evadrivd.ufo`, `Mndsmars.ufo`,
`floggen.ufo`) and `Example.ufo`, which are not bundle files, so it does
not pass as it is; its copy does.

## What a copy leaves out

`totala3.hpi` is part of the installer and is not a file of any bundle.
`Example.ufo`, and the other sample files that come with an install, are
not copied either.

Four maps that ship beside the game are not copied as loose files. Core
Prime already publishes each of them as its own map pack: Comet Catcher,
Luschinfloggen, Mounds of Mars, and PC Games' Evad River Delta.

## Installers

Three published Commander Pack installers are recognised without being
run, by the file's size and its SHA-256: the Windows installer
`setup_total_annihilation_commander_pack_3.1_(22139).exe`, the macOS
package `total_annihilation__commander_pack_en_1_3_15733.pkg`, and the
disk image for older Macs
`total_annihilation_commander_pack_2.0.0.10.dmg`. The 1997 demo installer
is separate from these three, and is recognised where it is today. An
attended start reads the Windows installer, when the installation is that
file, and copies the game out of it. The disk image is read in place: it is
not mounted. `--check-installer FILE` lists the bundles found in a
recognised installer and every file's SHA-256, and does nothing else. A
bundle with no file in the installer is left out.

## For a mod author

A mod names the id of each base game it runs on and each expansion it
needs. Run `oa-tool expansions` for the expansion ids. A mod that needs Core
Contingency names `totala` and `core-contingency`: the campaign comes with
Core Contingency, so the mod does not name the campaign as well unless it
uses the campaign's own files. The same ids are what a map pack names when
a map needs an expansion. Music is not a requirement of a mod's rules.
