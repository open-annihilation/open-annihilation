# The OAMAP standard

A map pack, `oamap.yaml` inside a `.oamap` file, adds maps to a game. It
carries each map and what that map draws: its tiles, its features, the
animations and models those features use, and a preview for the map picker.
A pack may hold a campaign instead: missions in their order, with their
briefings, scripts, sounds and films ([10. Campaigns](#10-campaigns)).
It can only ever add to a game. Whether a map fits is decided for the game
data and the mod it will be played with, before anyone plays it.

This document is the format and its rules as the engine implements them.
The archive a pack is shipped in is the mod package's; this standard names
what is different for maps and does not repeat the archive's rules.

## Contents

- [1. Goals](#1-goals)
- [2. The package](#2-the-package)
- [3. The manifest](#3-the-manifest)
- [4. The index](#4-the-index)
- [5. Names](#5-names)
- [6. What a pack holds](#6-what-a-pack-holds)
- [7. How a map fits](#7-how-a-map-fits)
- [8. Versions and releases](#8-versions-and-releases)
- [9. A full example](#9-a-full-example)
- [10. Campaigns](#10-campaigns)

## 1. Goals

A pack adds maps. It never replaces a unit, a weapon, a sound or a texture,
and two maps in one pack never have to see each other.

| Goal | What it means in practice |
| --- | --- |
| Maps only add | Playing a pack map mounts that map's files for one match and unmounts them afterwards. Nothing already in the game is replaced. |
| One manifest | `oamap.yaml` is what the packer writes, what the installer checks and what the game lists. A key spelled wrong is refused, so it is noticed. |
| Names travel | The name a map carries in the battle room and in a saved game is formed from its stem and the pack's id, and it has to fit both. |
| Players see the title | Lists and the map picker show the map's own title. The joined name is how the game tells maps apart. |

## 2. The package

A map pack is one `.oamap` file. The archive, the names it may hold and the
limits on its size are the `.oamod` package's
([4.6 The .oamod package](../mods/oamod-standard.md#46-the-oamod-package)):
the same zip, the same unpacked size, and the same refusal of links, of
device names and of paths that would not unpack on every system. Those
rules are not repeated here. The manifest `oamap.yaml` takes the place of a
mod's `oamod.yaml`, at the top of the archive or in the one folder the top
holds.

The manifest is the strict YAML a mod profile uses
([3.3 Strict YAML rules](../mods/oamod-standard.md#33-strict-yaml-rules)).
One document, one top-level mapping, no anchors and no block scalars.

**Where it installs.** Into `Documents/Open Annihilation/Maps/<id>`, by the
manifest's `id`, never by the file's name.

## 3. The manifest

`oamap` is `1`. A key that is not in this table is refused. `homepage`,
`tags`, `requires.engine`, `supportedGames` and `requiredExpansions` use
the same rules as a mod profile and a language pack; they are not defined
a second time for maps.

| Key | Required | Rule |
| --- | --- | --- |
| `oamap` | yes | `1` |
| `id` | yes | lower-case kebab-case, 1 to 32 bytes: words of `a`-`z` and `0`-`9` joined by single hyphens. It never contains `@` |
| `name` | yes | one line, 1 to 64 characters, the pack's name |
| `version` | yes | one line, 1 to 32 characters. Free text. Nothing orders it |
| `description` | no | one line, at most 120 characters |
| `homepage` | no | an `http` or `https` address, the shared package rule |
| `tags` | no | a list of lower-case kebab-case tags, the shared package rule. An empty list is refused; leave the key out |
| `supportedGames` | no | base-game ids: `totala`, `totala-demo`, `kingdoms` and `kingdoms-demo`. Leaving the key out means `[totala]`, or the one game a known `requires.base` names. An empty list is refused. At most 16, none repeated |
| `requiredExpansions` | no | expansion ids that must be on. Leaving the key out, or `[]`, means none. Each must extend a supported game. At most 16, none repeated |
| `author.name` | yes | 1 to 128 bytes. `unknown` when nobody is known |
| `author.email` | no | an e-mail address, such as `name@example.com` |
| `packaging.revision` | yes | an integer from 1 to 65535. It rises when the same version is packed again |
| `packaging.date` | yes | `YYYY-MM-DD`, a day that exists |
| `packaging.packager` | yes | 1 to 64 characters |
| `requires.base` | no | when written, `ta-3.1c`, `tak-30bb`, or a base-game id |
| `requires.engine` | no | the shared engine requirement, written in quotes. An unquoted `>` starts a block scalar, which is refused. Reading the manifest does not ask whether this Open Annihilation meets it |
| `requires.mod` | no | only beside a `campaign`: the `id` of the mod its missions are played with, and the mod's `name` for the player |
| `campaign` | no | the pack's missions, in place of `maps`. [10. Campaigns](#10-campaigns) |
| `maps` | unless `campaign` is written | 1 to 256 map entries in a packed manifest. A folder may leave the key out. [4. The index](#4-the-index) |

`requires.base: ta-3.1c`, when `supportedGames` is omitted, reads as
`[totala]`. `tak-30bb` reads as `[kingdoms]`, and a base-game id reads as
that id. When both are written, `supportedGames` is the list, and a base
of the other title is refused with a message that names both.
`requires` holds `base`, `engine` and `mod` and nothing else. `author` holds `name`
and `email` and nothing else. `packaging` holds `revision`, `date` and
`packager` and nothing else.

## 4. The index

`oa-tool pack` writes `maps`. A folder may leave `maps` out. The packer then
writes one entry for every map the folder holds that has a Network schema,
and every Kingdoms map, in byte order of the map's path. A Kingdoms map is
one whose OTA has a Map Data block, or whose terrain file is version
0x4000. A folder may instead list entries. Each
entry names a `stem` and may set `name`, `description` and `players`. A
value that is set replaces the one the packer would write, and it is checked
by the same rules as a packed entry. `size`, `preview` and `files` are always
computed, even when the folder sets them. A stem the folder does not hold is
an error. A map the folder holds that the list does not name is still packed,
and every field of that entry is computed. The listed maps come first, in the
order written, then the maps the list does not name, in byte order of their
paths.

In the packed manifest every entry is complete, and `files` is required. It
is not optional. The game lists a pack's maps from this index and does not
open the maps to do it.

`oa-tool pack FOLDER --game-dir DIR [--out FILE] [--force]` packs a folder
that holds this header. `--game-dir` is the game's data. A Total Annihilation preview reads
`palettes/palette.pal`. A Kingdoms preview reads `palettes/<kingdom>.pcx`
when the OTA names a kingdom, and `palettes/palette.pal` when it does not.
A kingdom name that contains `/` or `\` is refused. The pack stops when
`--game-dir` is missing. The palette file itself is not packed.
`--out` names the package; without it the name is
`<id>-<version>-r<revision>.oamap` in the current folder. `--force` replaces
a package that is already there.

The command writes each map's entry from that map's OTA and TNT, then keeps
a `name`, `description` or `players` the folder set for that stem. `name` is
the OTA's `missionname`, or the stem when that is empty. `description` is
the OTA's `missiondescription`, cut at a whole character to 127 bytes, and
left out when it is empty. `players` is the largest whole number in the
OTA's `numplayers` when that field is present and every number it names is
from 2 to 10. Otherwise `players` is the most start positions of any Network
schema. That count is from 2 to 10, or the pack stops. A `numplayers` that
does not parse, or that names a number outside 2 to 10, is not used, and the
packer prints one line naming the map. A largest `numplayers` greater than
the start positions is used, and the packer prints one line naming the map.
The folder's `players` replaces either result. A Kingdoms map uses
`numplayers` the same way. When that field is absent or not a list of whole
numbers from 2 to 10, `players` is how many Map Data specials begin with
`StartPos`, ignoring the case of ASCII letters. That count is from 2 to 10,
or the pack stops. There is no Network schema to count.

`files` lists the map's OTA and TNT,
then the feature files the map uses, in order of their paths. A Kingdoms map
also lists `maps/<stem>.crt`, `maps/<stem>.txt` and `maps/<stem>.tdf` when
the folder has them, and each terrain picture the terrain file names
(`terrain/<8 hex digits>.jpg`) when the folder has that picture and the game
does not already. A picture the game already has is needed from the game and
left out of the package. A feature file
two maps use is one file in the package and a line in each map's `files`. A
preview is `previews/<stem>.png`, drawn from the TNT's minimap and cropped to
the share the game's map pictures show, and it is not listed in `files`. The
manifest is the first file in the package. Sounds, units, weapons and the
palette are never packed. A file a map names that the folder does not hold
is reported as needed from the game and left out of the package. When every
map is a Kingdoms map and the header leaves `supportedGames` out, the packed
manifest says `supportedGames: [kingdoms]` and leaves `requires.base` out.
A header that writes `supportedGames` as only Total Annihilation, or that
names some other game, is an error: these maps are for Total Annihilation:
Kingdoms, and oamap.yaml names another game. A `requires.base` that already
names Kingdoms' profile, `tak-30bb`, is left as written.

| Key | In a packed entry | Rule |
| --- | --- | --- |
| `stem` | required | 1 to 40 bytes of ASCII letters, digits, space, `_`, `-`, `.`, `'`, `(` and `)`. It does not start or end with a space or a dot, and it never contains `@`. Stems are unique in the pack, ignoring the case of ASCII letters |
| `name` | required | the title players see. One line, 1 to 64 characters |
| `players` | required | an integer from 2 to 10 |
| `size` | required | `<width>x<height>`, each side an integer from 1 to 128 with no leading zero |
| `description` | optional | one line of at most 127 bytes. Left out when the map has none |
| `preview` | optional | a path under `previews/` ending in `.png`. Left out when the map has none |
| `files` | required | 2 to 1024 paths. Everything that map loads from the pack, and nothing else |

A path is relative, uses `/`, and has no empty, `.` or `..` part and no `\`,
`:` or control character. A map lists no path twice, ignoring the case of
ASCII letters. Under `maps/` the only paths are that map's own
`maps/<stem>.ota` and `maps/<stem>.tnt`, and both are listed. Every other
path is under `features/` and ends in `.tdf`, under `anims/` and ends in
`.gaf`, or under `objects3d/` and ends in `.3do`. Extensions are compared
without regard to case. A pack whose supported games are only `kingdoms` or
`kingdoms-demo` may also list that map's own `maps/<stem>.crt` (its
scenario), `maps/<stem>.txt` (its description) and `maps/<stem>.tdf` (a
per-map override, not a feature definition), and terrain pictures
`terrain/<8 hex digits>.jpg`, one folder deep. A pack that also supports
Total Annihilation keeps the shorter list. The scenario file is optional:
many maps have none.

Two maps in one pack may name the same path. A feature both of them draw is
one file in the pack and a line in each map's `files`. While a map is
played, nothing else in the pack is visible: only that map's `files` are
mounted, and they are unmounted when the match ends.

## 5. Names

A map has three names.

- The **stem** is the file name of its OTA and TNT, without the extension:
  `isle_of_ashes`, so `maps/isle_of_ashes.ota` and `maps/isle_of_ashes.tnt`.
- The **id** is the pack's id, `archipelago`. Ids are unique across a
  catalogue, so two packs do not share one.
- The **name** the battle room and a saved game carry is the stem, `@`, then
  the id: `isle_of_ashes@archipelago`. The pack's own files keep the plain
  stem. Players see the title the index gives, this map's `name`, in the
  map browser, the skirmish map list and the battle room's map list. When
  that title would read the same as another row, each pack map's row adds
  its pack's name in brackets. The title written in the map file is shown
  only when the index has no entry for the stem, and another language's own
  key in that file still comes first. A player who does not have the map
  yet sees the joined name. Choosing a row, the name sent to other players,
  a saved game and GET MAP keep the joined name. The game's own map rows
  stay their file names.

An id and a stem never contain `@`, so the name always splits back at its
last `@`. `a@b@archipelago` does not split: `a@b` is not a stem.

The joined name is at most 63 bytes. The battle room carries it in
`PlayerSetupInfo::map_name`, and a saved game's summary keeps it in
`LoadSummary::mission`. Both are C strings. The summary's field is the
shorter of the two, 64 bytes with the terminating NUL, so 63 bytes of name
fits there and in the battle room. A longer name is refused, and the
diagnostic names it:

```text
isle_of_ashes_and_the_outer_shoalsxxxxx@archipelago-remastered-x is 64 bytes; a map's name must fit in 63 bytes to travel in the battle room and in saved games
```

The length in that message is the name's own length in bytes. The stem is
39 bytes and the id is 24, both within their own limits, and the joined
name is one byte over.

## 6. What a pack holds

A pack holds:

- each map's OTA and TNT, under `maps/`. The map's tiles live in the TNT;
- feature definitions, under `features/`, ending in `.tdf`;
- feature animations, under `anims/`, ending in `.gaf`;
- 3DO models those features use, under `objects3d/`, ending in `.3do`;
- previews for the map picker, under `previews/`, ending in `.png`.

A Kingdoms pack may also hold, for each map:

- its scenario, `maps/<stem>.crt`, when the map has one;
- its description, `maps/<stem>.txt`;
- a per-map override, `maps/<stem>.tdf`;
- terrain pictures the game does not already have, `terrain/<8 hex digits>.jpg`.

A pack never holds:

- sounds. Maps have none of their own; a campaign's missions may
  ([10. Campaigns](#10-campaigns));
- units or weapons. They belong to the game or to mods;
- model textures. A model's textures come from the game or the mod;
- terrain pictures the game already has. Those are needs, not files of the pack;
- DDS pictures, a `.kmp` wrapper, or a mission `.cob` script;
- files of the original game.

A Total Annihilation pack does not hold a scenario, a description file, a
per-map override or a terrain picture. Those belong to a Kingdoms pack.

## 7. How a map fits

When a pack map is played, only that map's `files` are mounted, on top of
the game data and the mod being played, for that match. No other map, from
this pack or another, is mounted beside it. What remains is the original
rule: a map must not replace or contradict anything in the game or the mod
it is played with.

| Rule | Holds when | An example of it failing |
| --- | --- | --- |
| Isolated | Only the chosen map's files are mounted, for one match, and unmounted after it. | Isle of Ashes is the map being played, and a wreck that exists only in Black Shoals' files is still visible. |
| Adds only | None of the map's files exists in the game data plus the mod, ignoring case. | The map lists `features/trees.tdf`, and the game data or the mod already has that path. |
| New names | Every top-level section in the map's feature TDFs is new to the game data plus the mod, ignoring case. The map's own name is already unique by its `@` suffix. | The map's feature TDF opens a section `Tree01` that the game or the mod already defines. |
| Complete | Every name the map uses resolves in its own files or in the game data plus the mod. A Kingdoms map's scenario units count when it has a scenario, and each terrain picture it names must be in the map or the game. | The map's OTA names a feature `LavaVent` that neither the map's files nor the game and the mod define. |

A map may use the rocks and trees that are already in the game. It may not
redefine them.

**Fit depends on the mod.** A map can fit the base game and one mod, and
clash with another mod that already defines a feature it adds. The fit is
worked out against the base game and against each mod, per map. A Total
Annihilation pack whose map clashes with that base game is refused when it
is installed. A Kingdoms pack is not fit-checked at install while this game
is Total Annihilation: the lists grey it instead. A clash with one mod only
greys that map in the pickers, with the reason.

`oa-tool check` of a `.oamap` asks for `--game-dir`, the folder the game
would play, and checks a Total Annihilation pack against that base game. Each
`--mod FOLDER[=KEY]` adds a target after it, in the order given. The key
after the last `=` is kept. Without one, a catalogue origin record in the
folder supplies `id@release`, such as `ridge@28`. A folder with no release
uses the profile's id, and the check warns that the key has no release.

For each map and each target the check builds the store the game would:
the mod's folder first, then the base game, and that profile's data layout.
The check mounts that one map from the pack, runs the four rules, and
unmounts it before the next map.

The map lists and the battle room show a pack map's title. The joined name
is what is sent and saved. A map stays listed, and is greyed, when
`supportedGames` does not include the base game in use or an id in
`requiredExpansions` is off. Choosing it says why. It is not fit-checked
against the other title: a Kingdoms map is not compared with Total
Annihilation's folders, and a Total Annihilation map is not compared with
Kingdoms'. A Total Annihilation map that does not fit that base game
refuses the pack. A clash with a mod is reported, and the pack is still
accepted. Text prints one line per map and target, then each failure.
For a Total Annihilation pack, JSON adds `maps`, and each map's
`compatible` object lists `ta-3.1c` and then the mods.

For a Kingdoms pack `--game-dir` is a Kingdoms install, and there are no
other targets: `--mod` is refused. The rows are `kingdoms`, the game without
The Iron Plague, and `kingdoms+iron-plague`, the game with it, which is left
out when the folder does not hold it. The pack is refused when a map does not
fit one of them. A pack that lists `iron-plague` in `requiredExpansions` has
to fit the second row only, and the folder has to hold the expansion. Besides
the four rules, each map must

- have a start position inside the terrain for each of its `players`,
  `StartPos1` onward with none missing, and
- be at most 1,280 cells a side, the largest a battle plays.

**Clean** is policy, not an engine check. No file of a pack may be a file of
the original game. This version does not check that. The publisher's review
keeps those files out until a check is built; the check is deferred to the
post-build review.

## 8. Versions and releases

`version` is the author's text. It is never ordered, and two versions are
not compared as numbers. `packaging.revision` marks a repack of the same
version, so a file install still sees a newer build of that version when no
catalogue is involved.

A catalogue numbers releases of a package key and does not order version
strings. That is the mod standard's rule for catalogue releases
([4.7 Catalogue releases](../mods/oamod-standard.md#47-catalogue-releases)),
and it is the same for a map pack.

`requires.engine` is written in quotes (`engine: ">= 0.8.0"`). Without the
quotes, `>` starts a block scalar and the manifest is refused before the
requirement is read. A requirement this Open Annihilation does not meet is
still a valid manifest; meeting it is decided when the pack is installed.

## 9. A full example

`archipelago.oamap` holds two maps. They share one feature file. Black
Shoals has no preview of its own. The packed manifest is:

```yaml
oamap: 1
id: archipelago
name: Archipelago Pack
version: "1.2"
description: "Islands, shoals and the wrecks between them."
homepage: "https://example.com/archipelago"
tags:
  - islands
  - water
author: {name: Core Prime, email: maps@example.com}
packaging: {revision: 1, date: 2026-11-01, packager: oa-tool 0.8}
requires: {base: ta-3.1c, engine: ">= 0.8.0"}
maps: # written by oa-tool pack
  - stem: isle_of_ashes
    name: Isle of Ashes
    players: 4
    size: 16x16
    description: "A ring of ash."
    preview: previews/isle_of_ashes.png
    files: # all this map loads from the pack
      - maps/isle_of_ashes.ota
      - maps/isle_of_ashes.tnt
      - features/archipelago/islands.tdf
      - anims/islands.gaf
      - objects3d/wreck.3do
  - stem: black_shoals
    name: Black Shoals
    players: 4
    size: 12x12
    files:
      - maps/black_shoals.ota
      - maps/black_shoals.tnt
      - features/archipelago/islands.tdf
      - anims/islands.gaf
      - objects3d/wreck.3do
```

Before packing, the same header can name the stems and set the fields the
folder is allowed to choose. `oa-tool pack` still writes `size`, `preview`
and `files`, and it still packs a map this list does not name.

```yaml
maps:
  - stem: isle_of_ashes
    name: Isle of Ashes
    description: "A ring of ash."
    players: 4
  - stem: black_shoals
```

## 10. Campaigns

A pack may hold a campaign: missions played in order, for Total
Annihilation or for Kingdoms. One package holds `maps` or a `campaign`,
never both. The format is the same for both games.

```yaml
oamap: 1
id: lost-ghost
name: The Lost Ghost
version: "1.0"
supportedGames: [kingdoms]
author: {name: Core Prime}
packaging: {revision: 1, date: 2026-12-31, packager: oa-tool 0.9}
requires: {base: tak-30bb, engine: ">= 0.9.15"}
campaign:
  title: The Lost Ghost
  picture: previews/campaign.png
  closing: "The ghost is laid.\nThe realm sleeps."
  files: # shared by the missions
    - sounds/wail.wav
  missions: # in playing order
    - stem: Ghost1
      title: The Cave
      briefing: missions/Ghost1.txt
      difficulty: easy
      side: Aramon
      files:
        - missions/Ghost1.ota
        - missions/Ghost1.tnt
        - missions/Ghost1.cob
        - missions/Ghost1.txt
        - movies/postGhost1.bik
```

| Key | Required | Rule |
| --- | --- | --- |
| `campaign.title` | yes | one line, 1 to 64 characters: the title both games' campaign pages show |
| `campaign.picture` | no | a path under `previews/` ending in `.png` |
| `campaign.closing` | no | text shown once the last mission is won, at most 2000 characters. `\n` starts a new line |
| `campaign.files` | no | files every mission may use |
| `campaign.missions` | yes | 1 to 64 missions, in playing order |
| `missions[].stem` | yes | the file name of the mission's OTA and TNT, by a map stem's rules. With `@` and the pack's id it fits in 63 bytes |
| `missions[].title` | yes | one line, 1 to 64 characters |
| `missions[].side` | yes | the side the player plays. The missions of a Total Annihilation campaign share one side, `ARM` or `CORE` |
| `missions[].briefing` | no | the path of the mission's briefing text, one of its `files` |
| `missions[].difficulty` | no | `easy`, `medium` or `hard` |
| `missions[].files` | yes | what that mission loads from the pack |

A title holds none of `;`, `{`, `}`, `[`, `]`, `//` and `/*`: the games read it
from a campaign table.

**Files.** Besides a map's features, animations and models, a campaign may
hold sounds, `sounds/<name>.wav`, and computer player profiles,
`ai/<name>.txt`.

| Game | A mission's own files | Shared or named by its map |
| --- | --- | --- |
| Total Annihilation | `maps/<stem>.ota`, `.tnt` | `camps/briefs/*.txt` and `.wav`, `camps/hints/*.txt`, `camps/useonly/*.tdf`, `bitmaps/glamour/*.pcx` |
| Kingdoms | `missions/<stem>.ota`, `.tnt`, `.cob` (its script), `.txt` (its briefing), `.tdf`, `.crt`; `movies/<stem>.bik`, shown before it; `movies/post<stem>.bik`, shown after it is won | `terrain/<8 hex digits>.jpg` |

A campaign never holds a unit or a weapon. A campaign whose missions need new
or changed units names the mod that has them in `requires.mod`; the player
chooses that mod in the Library, and the campaign's page says so until then.

**In the games.** Each installed campaign is one entry on the New Campaign
screen of Total Annihilation, under its side, or in Kingdoms' campaign book,
beside the game's own. While it is played its files, and no other pack's, are
mounted. Its missions are shown to the game as `<stem>@<id>` and its table as
`camps/campaign@<id>.tdf`, so its saves and its progress are its own.
Removing the pack leaves the main story's untouched; installing it again
finds its progress as it was. A save whose campaign is not installed is not
offered. [Campaigns](README.md#campaigns) shows both screens.

**Fit.** The rules of [7. How a map fits](#7-how-a-map-fits) hold for each
mission with the shared files, but a unit a mission's OTA places and the game
does not know is no failure: the mission starts without it. The rules are asked
when the campaign is opened, for the game and the mod being played. `oa-tool
check` asks them too, of the campaign as one. One with a `requires.mod` is not
refused when it does not fit the game alone; the report still says so.

**Packing.** `oa-tool pack` packs a folder whose `oamap.yaml` has a
`campaign`. Only `title` is needed there. Missions the header does not list
come from the folder's one campaign table, `camps/<name>.tdf`, in its order
and with its titles and side. The packer finds each mission's files, the
features and profiles it uses, and draws `previews/campaign.png` from the
first mission's map when the folder has no picture of that name.
