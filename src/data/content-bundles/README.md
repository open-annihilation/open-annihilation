# Base games and expansions

`oa-data-content-bundles` is the built-in description of every base game and
expansion. Copying, checking, mounting and the Library read this one table:
an id, the English name, whether it is a base game or an expansion, the
base games an expansion extends, the expansions it needs, and each file's
copy name, the source names it may have, its size and its known SHA-256
values. The table holds names, sizes and hashes only.

The demo's installer is still recognised where it is today
(`demo_1997` in `oa/app/game_files/demo_installer.hpp`), by its size and SHA-256. The
archive it carries is copied into `Games/totala-demo` with that bundle's
record. This table names the unpacked archive, `TADemo.hpi`, with the same
size and SHA-256 that recognition checks. It does not repeat the installer's
size, hash or resource.

## Entry points

`oa/data/content_bundles.hpp` (namespace `oa::data::content_bundles`):

- `bundles` and `find_bundle` read the table.
- `requirement_closure` is what turning a set on needs, including itself.
  `removal_closure` is what turning a set off removes, including itself.
- `after_turning_on` and `after_turning_off` apply that to a set that is
  already on. Turning one on also turns on an expansion whose only missing
  need was that one. Turning one off turns off everything that needs it.
- `match_file` finds a file by a source path and its size, without regard
  to ASCII case. `known_hash` checks a SHA-256 against the file's known
  values.
- `oa/data/content_bundles/file_names.hpp` holds the comparison itself:
  `same_path`, `last_name`, `has_directory`, and `names_match`, which
  tells whether a name a source gives is one of a file's names. The copy
  and the macOS installer reader use it too.
- `oa/data/content_bundles/content_needs.hpp` reads `supportedGames` and
  `requiredExpansions` from the three package manifests. An id is a
  built-in base game or expansion. An omitted `supportedGames` means
  `totala` for a mod or a map pack, and every base game for a language
  pack, unless `requires.base` names a known base: `ta-3.1c` reads as
  `totala`, `tak-30bb` as `kingdoms`, and a base-game id as itself, and
  that game is then the list. When the written games are only the other
  title, the refusal names both.
- `oa/data/content_bundles/content_choice.hpp` is the player's choice. `present_bundles`
  says which bundles a set of files contains. `resolve_content_choice`
  reads a stored base game and expansion list, or `--content`.
  `turn_content_expansion` and `choose_content_base_game` apply the on/off
  rules. `parse_content_argument` reads `GAME[:EXPANSION,...]`.
- `installers`, `find_installer` and `known_installer_hash` are the three
  Commander Pack installers, recognised by size and SHA-256.
- `oa/data/content_bundles/record.hpp` reads and writes a bundle folder's
  `.oa-content` record. `parse_content_record` and `format_content_record`
  take bytes and return bytes. `read_bundle_folder_record` reads the record
  in one bundle folder. A field the reader does not know is ignored. A
  file the source did not hold is marked `not-in-source`, and one it held
  at another size also keeps that size, `source-size`. An expansion
  installed from a package names it, `package <sha256> <release>`, and
  `check_installed_package` compares that with the package a catalogue
  offers: current, missing, unrecorded or changed.
  `files_not_recorded` lists a bundle's files its record does not name yet,
  and `record_complete` says whether it names them all, copied or not in
  the source: only such a bundle is played.
- `oa/data/content_bundles/expansion_package.hpp` reads `oaexp.yaml` and
  checks that the files offered with it are the expansion's files, by
  name, size and SHA-256. `expansion_fixture.hpp` is the small table the
  tests install against. The game does not.
- `table_fault` is empty when every dependency names a real bundle and
  following the needs reaches no cycle.

## State

None. The table is fixed for the process. Pointers from `find_bundle`,
`match_file` and `find_installer` address it.

## Invariants

- The ids are `totala`, `totala-demo`, `campaign`, `core-contingency`,
  `battle-tactics`, `music`, the developer's unit and tileset ids,
  `boneyards`, `kingdoms`, `iron-plague`, `kingdoms-demo` and `kingdoms-boneyards`.
  `oa-tool expansions` lists the expansion ids in table order.
- Campaign, music, the tilesets and `boneyards` extend `totala` and need no
  expansion. Core Contingency and Battle Tactics need the campaign. The
  developer's units need Core Contingency. The Iron Plague and `kingdoms-boneyards` extend
  `kingdoms` and need no other expansion. Nothing extends `totala-demo` or `kingdoms-demo`.
- The optional `kingdoms-boneyards` package is named The Boneyards. Its
  catalogue entry lists `kingdoms` in both `supportedGames` and `extends`.
  The console ships with the game, so the package holds just
  `Boneyards/version.txt` with a version digit (1 or 2) and a line feed, and
  `Boneyards/server.byd`, the servers offered at login. The package chooses
  the list's bytes, up to 4,096 of them, so it has no known SHA-256.
  The package release and digest belong to the installation record.
- A file's copy name, or a source name, plus its size, belongs to one file.
- Results that list bundles follow the table's order.
- The installer archive `totala3.hpi` and the sample `Example.ufo` are not
  files of any bundle.

## Tests

`data-content-bundles` looks bundles up, follows both closures, turns a
bundle on and off from a set, matches a file by name and case and size,
checks a known hash and a different one, and checks that the table's own
dependencies hold. The demo archive's size and hash are the ones
`demo_1997` checks. The `boneyards` file list is compared with names, sizes
and hash prefixes held in the test, and a file of that archive's name at
another size does not count as the expansion.

`data-content-record` writes a record and reads it back, refuses a record
it does not understand, keeps a record that carries a field it skips, and
tells a record that names every file of its bundle, in any case, from one
a stopped copy left. It writes and reads the package line, skips one it
cannot use, writes none for another bundle, and decides a package that is
current, missing, unrecorded or changed.

`data-content-choice` turns an expansion on and off, chooses a base game,
clears a mod whose required expansion went off, reads a player with no
stored base game as totala with every copied expansion that can be on, and
reads `--content`.

## Kingdoms files

`src/kingdoms_files.inc` lists the files of Kingdoms, the Iron Plague and
the Kingdoms demo. `tools/bundle_table_entries.py` prints those rows from
an install of Kingdoms and writes no file. The three runs below are that
list, apart from the eight-line header and the blank lines between the
three blocks. `--root` is the install.

```
python3 tools/bundle_table_entries.py --root <install> --array kingdoms \
  --file boneyards.hpi --file boneyards2.hpi --file data.hpi \
  --file english.hpi --file Jersey.hpi --file maps.hpi --file meta.hpi \
  --file missions.hpi --file sections.hpi --file terrain.hpi \
  --file V2Rocket.hpi --file V3Rocket.hpi --file Startup.tdf \
  --file Keys.TDF --file 00000407.256 --file 00000409.256 \
  --file 0000040a.256 --file 0000040c.256 --file 00000410.256 \
  --file kingdoms.esk --file Kingdoms.key --file kingdoms.mmz \
  --file KINGDOMS.ID --under Maps --under Music --under Movies
python3 tools/bundle_table_entries.py --root <install> --array iron_plague \
  --file IPData.hpi --file IPEnglish.hpi --file IPMissions.hpi \
  --file IPSections.hpi
python3 tools/bundle_table_entries.py --root <install> --array kingdoms_demo \
  --file demo.hpi
```

## Limitations

A file whose hash is not one listed here is still a copy of that file when
its name and size match; callers decide what to say about it. The table
does not say where a bundle is installed, and it does not read an
installer. Music is an expansion like the others; callers that compare
rules leave it out themselves. The choice is not mounted here, and the
note token `required-expansion` is not the sentence the player reads.
