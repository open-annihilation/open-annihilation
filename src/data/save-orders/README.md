# Saved orders

The order writer and reader both games call. `oa-data-save-orders`
(`oa/data/save_orders.hpp`, namespace `oa::data::save_orders`) writes one
order into an open saved-game account and reads it back: the order blob, the
mission name, the unit type of a build mission, and the goal.

The caller supplies every difference. `TypeTableLayout` gives the stride of a
unit-type record and where its name, skip flag and id sit. `OrderRecordLayout`
gives the saved-order record's size and the positions of the owner, the
mission, the goal kind and the type parameter. `OrderKeys` gives the key
suffixes, the type-name format, the blob size and the longest blob name.
`OrderHooks` gives the mission names, the owner tests, the build-mission
names, the name order and the goal readers. This module stores no game's
records, key text or script names.

A type name is not written again once its key exists, and types 0 and past
the table are not written. A saved type name is matched with the caller's
compare, from the second record, and the id in that record is returned. With
no saved name, types are counted from the second record, skipping those whose
skip flag is set, and the match is one below the record found. An order with
no goal does not open a goal blob. A goal kind the caller does not list
leaves the goal clear, and also clears the order's mission when the caller
asks.

The formatted keys use at most 128 bytes, and an order blob or saved-order
record larger than 256 bytes is refused. A unit-type name is copied up to
128 bytes. These are limits of this module, not a game's record sizes.

Total Annihilation's records, key text and goal blobs stay in
`oa/data/persist/save_orders.hpp`. Its five order calls pass that game's
layout, so existing callers keep their signatures.

Tests: `save-orders-record-shape` round-trips a made-up record shape whose
stride, field positions, key text and script names are not Total
Annihilation's. The persistence module's order tests keep that game's bytes.
