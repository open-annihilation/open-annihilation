# Display table release

Releases the lookup tables a display owns when that display shuts down.
Both games shut a display down this way. The record type supplies the five
slots as pointers or store references. The caller supplies the flag word,
the flag bit of each table in release order, and whether a released slot
is cleared. No flag word, bit or record layout is fixed here.

## Entry point

`oa::present::display_tables::release_owned_tables` walks the caller's
tables in the order given.

- A set bit releases that table. A clear bit leaves the slot alone.
- A null table whose bit is set is released too.
- The releaser frees the bytes. It is not asked to clear the slot.
- When the caller asks for a released slot to be cleared, the slot is set
  to null after the release. Otherwise the slot is left as it was.
- The flag word is not modified.

## Callers

Both games release shade, alpha, light, gray and blue in that order.
Total Annihilation clears each released pointer. Kingdoms passes each table
reference to its owner and leaves the reference in place.

## Tests

`present-display-tables` runs the release on the display record and on a
second record whose size and pointer offsets are not the display record's.
The flag word is passed in, not read from the record. A one-slot list
releases only that slot.

Nothing in this module is waiting on a body.
