# Replay shelf

The Library's replays, for whichever game is running
(`oa/ui/replay_shelf/replay_shelf.hpp`, `oa::ui::replay_shelf`). One `Shelf`
hangs off the Library's one host (`oa::ui::oa_layer::LibraryHost::replays`).
It holds the index of a Recordings folder, the worker that reads the folder,
the replays the player keeps and those an export wrote, and it fills the
rows the Replays section shows. The files themselves are read by
[`oa::data::replays`](../../data/replays/README.md); the section's model is
[`oa::ui::library`](../library/README.md).

A game fills a `Source` for each call that reads its folder.

- `recordings`: the folder its replays are in. Empty when the player has no
  folder; nothing is then saved.
- `reader`: reads the game's own kinds of recording. With no `fill` the shelf
  lists `.oademo` and `.tad` files.
- `recording_on` and `keep`: the player's settings, which the section shows.
- `trash_left` and `trash_refusal`: where trash copies are noted, and a
  reason that stops every move.
- `reads_timelines`: this build can read replays for their timelines.
- `context` and `row`: called once for each row of a fill. The game adds the
  row's picture, its timeline and what it still needs, and answers `unread`,
  `read` or `left_out`. The fill counts the section's "Reading…" line from
  those answers. A null `row` leaves every row out of the count.

## Entry points

- `shelf(host)` returns the host's shelf and makes it at its first use.
  The host frees it, which stops its worker. Resetting `host.replays` makes
  the next use read the folder and the marks afresh.
- `scan(host, source)` loads `kept.json` and `exported.json` once, asks the
  worker to read the folder, and marks the shelf as reading at once. The
  first read loads `Recordings/.replays/index.json` first. Files the index
  holds unchanged are not opened again.
- `pump(host, source)` takes what the worker has done, on the main thread.
  While the folder is read for the first time the rows show as they are
  read. A read that ended becomes the index, less the files the trash took
  meanwhile; a timeline or a watched tick stored while it ran is kept; the
  marks follow a file that moved; the index and the marks are saved.
- `fill(host, source, inputs)` writes the section's inputs: the kinds, today,
  the settings, how far a read is, and a row for each replay with its kept
  and exported marks and its local day and time.
- `keep(host, source, paths, on)` marks replays in `kept.json` and saves it at
  once. `remove(host, source, paths)` moves files to the system's trash and
  drops their rows, index entries and marks; a file the trash refuses stays.
  Neither fills the rows: the game does, since it adds its own to them.
- `ask_import` and `take_import` copy a replay opened from outside into
  Recordings on the same worker, ahead of a read. `import_sentence` is what
  the player is told of it.
- `reading(host)` is true until a read has ended and `pump` took it.
- `store_watched_place(host, source, path, tick, finished)` keeps where a
  Watch was left, or clears it when the replay had ended.
- `path_below(recordings, file)` is a file's path as the rows name it.

## Sharing

`Sharing` in `share.hpp` keeps the session for one run and runs the sign-in
and upload worker. The Library host supplies a `ShareSource` for each press.
Total Annihilation prepares an archive. Kingdoms checks the file and sends
its bytes unchanged for [Core Prime to clean](../../../docs/kingdoms/recordings.md#sharing-on-core-prime).
Both use the [content service](../../app/content/README.md) for the list
and download keys.

## Export

`export.hpp` runs the Library's Export dialog for either game: it measures
each replay on a worker, asks for a folder, writes the files one at a time
beside a `.part` name, marks them exported and tells the dialog. A name whose
`.part` is there already is another export's, and the file takes the next free
one. A game gives an `ExportGame` for each call:

- `maker`: how its files are measured and written, and the `kinds` it
  offers. The worker calls these, so they touch no runtime.
- `refill`, `open_folder`, `window` and `unattended`: how the rows are filled
  again, a folder is shown, whose dialog asks, and whether nobody answers.

`act_on_export` takes the section's presses, `begin_export` opens the dialog
on named replays, and `step_export` moves it on each frame.

A game's remaining code uses the same helpers, so there is one of each:
`log`, `replay_file`, `shown_rows`, `shown_replay`, `local_when`,
`read_text_file`, `marks_waiting`, `damaged_kept_texts`, `salvage_kept_file`,
`mark_exported`, `move_one` and `drop_moved`.

Total Annihilation's host (`src/totala/app/runtime_library_replays.cpp`) adapts
this module and adds Watch, what an export writes, the index pass, the maps'
pictures and the packages a replay needs. Kingdoms' (`src/kingdoms/app/src/runtime_game_surface.cpp`)
adds Watch, what an export writes and the maps' pictures.

## Tests

`ui-replay-shelf` (`tests/replay_shelf_test.cpp`) runs the shelf on a bare
Library host with no game: a scratch Recordings folder of two recordings is
listed, a replay is kept, and one is deleted. A second folder is listed
through a game's own reader. A game that writes one kind of file exports two
recordings into a folder, and a watched place is kept and cleared.
