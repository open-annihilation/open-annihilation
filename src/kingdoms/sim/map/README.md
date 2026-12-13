# Kingdoms map routines

Target `oa-kingdoms-sim-map`, header `oa/kingdoms/sim/map.hpp`, namespace `oa::kingdoms::sim::map`.

Picture-row setup stays with `rows`. The cell routines read a plot's feature, pack a path cost, visit a path rectangle, snap a structure onto its footprint cells, and report whether a footprint sits on a road.

`MapPlot` is one terrain cell. A feature word below `feature_index_limit` is an index. `feature_continuation` steps back to the anchor and returns that word as stored, including when the anchor word is itself a sentinel. Any other word at or above the limit is `feature_none`.

`store_path_cost` writes a cost into a packed grid. The class's kept bytes supply the column count; the grid words are passed beside the class. A row below zero indexes the words before the grid. A cost wider than three bits spills, and the top bit of each four-bit slot is left as it was.

`visit_path_rectangle` clamps a rectangle to the grid stored in the class's kept bytes and scores every remaining cell twice. The origin's low half is the x cell. The start subtracts the class footprint; the extent does not.

`snap_structure_position` runs only when the definition's movement code is 0. It places each horizontal position on the footprint grid and stores the footprint height in the integer half of the vertical position.

`footprint_on_road` returns 1 for a moving ground unit whose footprint cells are all roads. A footprint with no cells counts as on a road. The plot lookup, the cell score and the footprint height are supplied by the caller.

`map_cell_not_implemented()` is empty. `kingdoms-sim-map-cells` checks these routines. `kingdoms-sim-map` checks the picture-row list.
