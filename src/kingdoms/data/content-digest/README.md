# Kingdoms content digests

Digests of the files a Kingdoms match plays beyond its unit and weapon
values, one digest per kind so a room can name what differs.

Header `oa/kingdoms/data/content_digest.hpp`, namespace
`oa::kingdoms::data::content_digest`, target
`oa-kingdoms-data-content-digest`.

## Entry points

- `content_digests(store)` reads the mounted store, with any mod folder and
  mutator layer applied as the match reads it, and returns a `Digests`: one
  SHA-256 per kind, in `Kind` order. Given a test for the files a battle
  plays, it leaves out the others: players whose unit files differ compare
  only what the units they share need.
- `kind_name(index)` gives the words a room names a kind with: scripts,
  models, feature definitions and menus.

## What each kind covers

| Kind | Files |
|---|---|
| scripts | `scripts/*.cob` |
| models | `objects3d/*.3do` |
| features | `features/**/*.tdf` |
| menus | `guis/*.gui` |

Each digest is the shared `mutators::layer_digest`, which both games' rooms
compare mutators with, over the effective files of its kind in name order:
each file's name and the bytes the store reads for it. A file one
machine has and the other lacks, a loose or layer file that replaces an
installed one, and any changed byte in a file therefore change that kind's
digest and no other kind's. The unit and weapon values a match plays are
not covered here; the room compares those from the loaded unit table.

## State

None. Each call reads the store as it stands.

## Tests

`kingdoms-data-content-digest` builds a store from an in-memory layer with
one file of each kind, checks that two such stores agree, and that changing
one file, or adding one file, changes only its own kind's digest.
