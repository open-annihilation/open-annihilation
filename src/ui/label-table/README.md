# Status-label table

Header-only table both games use to register status labels, keep them in name
order, and look one up. Target `oa-ui-label-table`, header
`oa/ui/label_table/table.hpp`, namespace `oa::ui::label_table`.

The caller supplies the record and the storage. A record is copied whole.
The table reads only its `name`, a NUL-terminated string, so any other field
stays with the record it belongs to. The caller also says how many records
fit. An insert that would pass that capacity is refused and the table is
left as it was. The table does not grow the storage: a caller that keeps a
growable buffer grows it before inserting.

Names ignore ASCII case. The order is not stable. Sixteen records or fewer
are insertion-sorted; a longer range is a median-of-three quicksort that
leaves runs of 16, then an insertion sort of those runs.

A missing name looks up as index 0, and the index is a byte. `labels_clear`
sets the live count to zero and leaves the stored records in place. A game
that fills the table once and keeps it does not call `labels_clear`.

`ui-label-table` builds the table on a record whose name is neither the
first field nor the last, checks that the other fields move with the name,
that a block past the caller's capacity is refused, and that clearing the
count drops the live labels.
