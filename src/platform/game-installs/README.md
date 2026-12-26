# platform/game-installs

Folders of a game found where GOG, Steam, Heroic, Lutris or Bottles put
them, so that a player who installed the game with one of those programs
starts playing without choosing a folder. The search takes a descriptor:
the game's Steam id, an optional GOG product number and the marker files
its folder must hold. `find_candidates(roots)` asks for Total Annihilation.
Resolution
([src/totala/app](../../totala/app/README.md), `resolve_game_directory`) plays the one
usable folder found and remembers it, and offers several in the in-engine
folder chooser; `--game-dir` and a usable remembered folder always come
first. The module also gives the locator its places (`locator_places`,
`locator_place_facts`): Home, Desktop, Documents, Downloads, Applications
or Program Files, the volumes, a Steam Deck's microSD cards, and a Steam
Proton prefix, Heroic, Lutris and Bottles when those folders exist.
`path_under_home` writes a folder under the home folder as `~/…`.

The setup's game step uses the same module to decide which places are rows.
`drop_folder_name` names Downloads, Desktop and Documents. `offer_as_installation`
is false for those, for the home folder, for a folder with no game archive,
and for a folder that also holds an installer file. `offer_from_folder` lists
the installer files directly inside a folder and says whether the folder
itself is a row. `rank_setup_sources` drops a loose folder, then orders the
rest by how many built-in bundles they hold, then whether they hold the base
game ahead of only the demo, then how many expansions. An installer and an
installation rank together, ahead of a loose folder. The first place is the
one the step selects.

`oa/platform/game_installs.hpp` (namespace `oa::platform::game_installs`):

- `search_roots_under(home)` gives the usual places under a home folder:
  Steam's folders (`~/.local/share/Steam`, `~/.steam/steam`,
  `~/.steam/debian-installation`, Flatpak's
  `~/.var/app/com.valvesoftware.Steam/.local/share/Steam` and Snap's
  `~/snap/steam/common/.local/share/Steam`), `~/GOG Games`,
  Heroic's config folders (`~/.config/heroic` and Flatpak Heroic's),
  the folders whose children are Wine prefixes (`~/Games` for Lutris, then
  `~/.local/share/bottles/bottles` and Flatpak Bottles' bottles), and
  `/run/media`, where removable drives such as an SD card mount. A Steam
  Deck uses these places, so a library on a card is found when Steam's
  library list names it.
  `default_search_roots()` gives the places for this machine. On Linux,
  `search_roots_under($HOME)`, with `XDG_DATA_HOME` and `XDG_CONFIG_HOME`
  honoured when they are absolute. On macOS, Steam under
  `~/Library/Application Support` and the two Applications folders. On
  Windows, `windows_search_roots` of the registry and the usual folders:
  Steam's own folder, then Steam under Program Files; GOG's `GOG Games` on
  the system drive and GOG Galaxy's Games folders, then each game folder
  the registry names. Elsewhere none.
- `find_candidates(roots, game)` returns every folder holding every marker
  file of `game` (matched without regard to case), in this order:
  - Steam's own folder and every library its `steamapps/libraryfolders.vdf`
    and `config/libraryfolders.vdf` name. A game with an app number needs a
    matching `steamapps/appmanifest_<id>.acf` and the folder its `installdir`
    names under `steamapps/common` (a name with a separator is refused).
    Without an app number the search checks the direct children of
    `steamapps/common` and `steamapps/compatdata/<number>/pfx/drive_c/GOG Games`
    for the marker files. It follows a link to a game folder, so a game moved
    to another drive is found, and stops at the candidate limit. Kingdoms uses
    this search with `data.hpi` and `maps.hpi`.
  - each GOG folder: a child holding a `goggame-<id>.info` record (a leading
    dot and any case are accepted) of the descriptor's product, or of any
    product when the descriptor names none. A record that states a different
    `gameId` is refused; a record that states none is accepted on the file
    name. A macOS application wrapper keeps that record in the outer
    application's `Contents/Resources`. The application GOG ships nests a
    second application under `Contents/Resources/game`. The search lists that
    `game` folder once, opens each application there, and walks its real
    `Contents/Resources/drive_c` (the `drive_c` link at the inner
    application's root is not followed). The outer record stands for the
    inner game folder, which has none of its own. The folder offered is the
    folder on that drive that holds the marker files:
    `drive_c/Program Files/GOG.com/<game>`. A wrapper that keeps its own
    `Contents/Resources/drive_c` is searched the same way. A wrapper with no
    matching record is left out;
  - each `install_path` of Heroic's `gog_store/installed.json`;
  - each Lutris prefix's `drive_c`, then each Bottles bottle's, searched
    `prefix_search_depth` (4) folders deep, leaving out drive_c's `windows`
    and `users` folders, every folder `folder_cannot_hold_game` names
    (Library, caches, picture and film folders, source-control and package
    folders, and the like), and every link to a folder, and not below a
    folder that holds the marker files. A wrapper such as `Game.app` is
    still walked, so a game under `drive_c` inside it is found.

  A folder a store records under the game's name, without every marker
  file, is not offered. Heroic, Lutris and Bottles are the Linux places.

  Each folder is returned once, by its canonical path, marked removable when
  it lies under a removable drive's mount, and at most `most_candidates` (32)
  are returned. A place that does not exist or cannot be read is passed over.
- `library_folders`, `manifest_install_dir`, `gog_game_record` and
  `heroic_install_paths` read the files: Steam's text key-values (quoted
  strings with their escapes undone, bare words, braces, `//` comments; the
  older library list that names each library by a number is read too), a
  GOG info record's `gameId` and `name`, and Heroic's JSON (a reader of its
  own: strings with every escape, `\u` pairs included, as UTF-8). Text that
  breaks off or breaks its format ends the reading, and what was read before
  the fault is kept. `descriptor_of` builds a descriptor from a game record.
  The record names a Steam id and one marker file and no GOG product, so a
  GOG folder is accepted when it holds the marker file. A caller that knows
  the product number passes it, and a folder of another product is left out.
- `source_words` gives the words for where a folder was found ("your Steam
  library", "your Steam library on the SD card", "GOG", "your GOG library
  on the SD card", "Heroic", "Lutris", "Bottles"), which the main menu's
  notice and the chooser show.
- `found_install_notice` gives the main menu's words for a found folder,
  for the game it is given: "Playing Total Annihilation from your Steam
  library:" and the folder on the next line.
- `holds_game_archive(folder)` tells whether a folder holds the game's marker
  archive; the chooser's browser marks game folders with it.
- `home_folder()` and `drive_folders()` give the browser's places: the home
  folder (`HOME`, or `USERPROFILE` on Windows) and the drives other than the
  system's (on Linux the folders under `/run/media/<user>` and
  `/media/<user>`, on macOS the volumes under `/Volumes` but the start-up
  disk, on Windows the drive letters from D: on).

## Bounds

Every read is bounded by a named limit: a library list, a manifest or a GOG
info record is read up to `library_file_limit` (1 MiB) and Heroic's list up
to `heroic_file_limit`
(4 MiB); at most `most_library_entries` (256) libraries or install paths are
taken from one file; the key-values and JSON readers follow at most
`most_nesting` (64) nested blocks; a folder is listed up to
`prefix_entries_limit` (4096) entries, and at most `prefix_folders_limit`
(2048) folders are looked into below one prefix's `drive_c`.

The module reads files and lists folders; it writes nothing and reads no
game state. It does not decide what can be played: resolution checks each
folder found with the engine's own inspection (`inspect_game_install`).

The marker archive's name and the Steam app id come from the game record
(`oa/platform/preferences/identity.hpp`, `total_annihilation()`). A second
game supplies its own record: its marker, its store id, its archive plan,
its hashed installers and its folder and preference names. This module reads
the marker and the Steam id from that record through `descriptor_of`; it
does not keep a second copy of them, and it does not name a GOG product of
its own. A caller that knows one passes it on the descriptor.

## Tests

`platform-game-installs` builds synthetic home folders in a temporary
folder: a native Steam with its own library and an SD-card library under a
stand-in for `/run/media` (named twice, beside a library that is not there,
one whose manifest names a folder outside `steamapps/common` and one with no
manifest), `~/.steam/steam` as a link to the same Steam, a Flatpak Steam with
no library list, Heroic native and Flatpak (another game's folder, a folder
also found in Steam, a relative path, a list cut short), a Lutris prefix
with copies of the archive where the search never looks, and a Bottles
bottle with the game four folders below `drive_c`. A further prefix leaves
a game inside `Library` unfound and still finds one under `Game.app`. A
further layout builds a Steam library, a GOG library and GOG macOS
application wrappers for two descriptors. One wrapper is the nested
application GOG ships, info record and `drive_c` link included, and a copy
of that tree without the marker files. It leaves out a folder that carries
a game's name without its marker files. It checks what is found,
in what order, each folder once, the removable mark, `TOTALA1.HPI` in any
case and the `most_candidates` limit; and it feeds each reader well-formed
and malformed text (cut short, an extra close, a key with no value, too deep,
bad escapes, a lone surrogate, a missing comma). `windows_search_roots` is
checked from folders given in place of the registry. The card also holds a
game with two markers and no app number. `kingdoms-game-files-import` checks
the desktop library lists and opens both a base game under Proton and a
copy with The Iron Plague in a second library.

## Limitations

Lutris's own database, which also names the folder, is not read: its
prefixes are searched instead. Heroic's lists of other stores are not read,
since Total Annihilation is sold on GOG and Steam. A game copied to a plain
folder, not a Wine prefix and not a GOG folder with its info record, is
found only by the chooser's browser, `--game-dir` or the system's folder
dialog. The nested application GOG ships, under `Contents/Resources/game`,
is opened; a game application nested any deeper than that one `game` folder
is not.
