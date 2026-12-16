# Feature list move

Moves one record of a feature pool from the list that holds it onto another.
Both games thread a pool this way. The record type supplies the stride and
the positions of the next and previous links. The caller supplies the table,
the addresses of the heads, and whether a slot outside the table is left
untouched.

## Entry points

`oa::sim::feature_lists::initialize_free_list` clears the supplied records and
links them in slot order. The caller starts the free head at slot zero and
leaves the active and settled heads empty.

`oa::sim::feature_lists::move_slot` unlinks the slot and pushes it onto the
destination head.

- An empty link is −1. A record stores it in 16 bits. A head stores it in
  32 bits, so an empty head is the all-ones pattern. A head is read and
  written as a signed index even when the word is stored unsigned.
- When the previous link is empty, the sign-extended next link is written
  into the first supplied head whose value equals the slot. The caller
  passes the heads in the order they are searched.
- Otherwise the previous record's next link becomes this record's next
  link. When the next link is not empty, that record's previous link
  becomes this record's previous link.
- The previous link is then set empty, the next link becomes the low 16
  bits of the destination head, and the destination head becomes the slot.
  When the new next link is not empty, that record's previous link becomes
  the low 16 bits of the slot.
- The destination head is read after a searched head has been updated, so
  a destination that is one of the searched heads sees that update.
- A link other than the empty link is followed even when it names no record
  in the table. The caller keeps those links inside the table.

## Callers

The placed-feature pool passes its own record and asks for a slot outside
the table to be left untouched. Another caller passes its own record type,
its own head addresses, and its own choice of that check. No head address
or record size is fixed here.

## Tests

`feature-list-move` runs the move on a record whose size and link positions
are not those of a placed-feature record, including a slot the check would
reject and a destination that is one of the searched heads.
