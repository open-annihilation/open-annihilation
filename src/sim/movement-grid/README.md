# Movement grids

Both games widen a changed rectangle to the west and north by the movement
footprint. The east and south bounds use an unsigned comparison with the grid
dimensions, even when the packed coordinate or extent is negative.

A whole-map build samples each row, then reads back those scores one column at
a time. Both passes keep the minimum over the footprint. A clear footprint
next to a cost below the clear threshold receives the edge grade. The original
game uses 3 and 1. Kingdoms uses 6 and 4 and also records blocked cells in the
high bit of each nibble. The caller owns the line buffer and supplies the plot
classification and packed cell operations. The movement-map and
kingdoms-sim-class-grid tests exercise the two sets of rules.

`rebuild_rows` makes the same grid from north to south, a whole row at a time:
it holds only the finished first passes of the rows a footprint spans, stores
each row once and never reads the grid back. Total Annihilation's maps are
built with it.
