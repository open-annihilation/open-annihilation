# Kingdoms map routines

Target `oa-kingdoms-sim-map`, header `oa/kingdoms/sim/map.hpp`, namespace `oa::kingdoms::sim::map`.

Picture-row setup stays with `rows`. The cell routines read a plot's feature, pack a path cost, visit a path rectangle, and report whether a footprint sits on a road.

`MapPlot` is one terrain cell. A feature word below `feature_index_limit` is an index. `feature_continuation` steps back to the anchor and returns that word as stored, including when the anchor word is itself a sentinel. A step that reaches before the first plot reads whatever lies there, and the caller owns that memory. Any other word at or above the limit is `feature_none`.

`map_store_packed_3bit` writes a cost into a packed grid. The class's kept bytes supply the column count; the grid words are passed beside the class. A row below zero indexes the words before the grid. A cost wider than three bits spills, and the top bit of each four-bit slot is left as it was.

`map_visit_clamped_rect` clamps a rectangle to the grid stored in the class's kept bytes and scores every remaining cell twice. Both scores are discarded, and the called routine writes no memory. The origin's low half is the x cell. The start subtracts the class footprint; the extent does not. A rectangle with no cell left returns without scoring. An unset score ends the program when a cell remains.

`map_snap_immobile_to_cell` uses the [build grid](../../../sim/build-site/README.md) to centre a structure and asks `footprint_height` for the height at its first cell. An unset lookup ends the program for a structure. Mobile units keep their positions without a lookup.

`map_footprint_cells_marked` returns 1 for a moving ground unit whose footprint cells are all roads. A footprint with no cells counts as on a road, and the lookup is not called. An unset lookup ends the program when a cell is visited.

`map_cell_not_implemented()` is empty. `kingdoms-sim-map-cells` checks these routines. `kingdoms-sim-map` checks the picture-row list.

The minimap blends sight classes into a picture and draws the shroud on a six-by-six grid. Both view shifts subtract half the map dimensions with 32-bit wraparound. A new match stores the build labels and prepares eleven seats. Three groups after the selected weapon and one after the animation list each hold an unset byte and three zero 32-bit words. After the phase clock resets, the four words after plot memory (height bytes, columns, rows and one reserved word) and the six unit grid words (reference, columns, rows and three reserved words) are zero. `kingdoms-sim-map-minimap` checks these routines.

Path marks, the octant of a step and a held call are in `paths`, with bounded word lists and a clock-padded tail. A word or byte list keeps the storage its owner gives, and a count past that storage ends the program. `sim_move_unit_cell` stores a position and, when the cell or the occupy code changes, clears the old footprint ids and links the unit with the footprint routines before setting the position-written bit. `sim_play_weighted_named_sound` picks a named row, resolves its clip name and plays the chosen sound at a position with the positional play. A group of -1 plays nothing. `path_not_implemented()` is empty. `kingdoms-sim-map-paths` checks these routines.

Sight disks, free cells and typed fields are in `areas`. A disk paints or clears the seat's line of sight, and a cell that has moved is refreshed. A free cell is the first open plot in a window, or the window's centre. Typed fields decode a number, a unit type or a name. The first listed map is opened and both name lists are released. A map load keeps every entry of the groups for one seat, plants an Anywhere window and the file's areas on the record it appends, packs each kept pair into a 33-byte record, stores one note, and then releases the scratch record. Loaded pictures and surface slots are released together. `area_not_implemented()` is empty. `kingdoms-sim-map-areas` checks these routines.

Cell grades, a shore walk, an aim point, water spray and footprint links are in `footprint`. An open cell with no road grades 6 and a road can keep 7. A blocking feature that decays grades 1, and one that does not decay rejects the cell. A continuation whose anchor holds no feature leaves the grade alone. A gate grades 3. `map_grade_cell` takes an optional window: a grade is stored one above its value, so a rejected cell stores 1 and 0 is the empty slot; without a window every cell is graded afresh. A droplet stops when the ground under it reaches the sea level or higher. A flying unit asks the flying-footprint step to restore the cells it last wrote. `footprint_not_implemented()` is empty. `kingdoms-sim-map-footprint` checks these routines.

Plot lookup, ground height, metal nibbles, placement, area damage and the terrain and segment pictures are in `terrain`. A cell on the map but outside the plot list ends the program. The first metal's bits above fifteen are lost in the saved byte; the next metal's bits above fifteen spill into the high nibble, and a load keeps four bits. A hover unit takes the higher of the ground and the sea line, and the ground is read again when it wins. A tracked point stores the cruise height on the point's y and rewrites the heading once the move is long enough. Area damage plays a sound, may spawn an effect, and either attributes a value or scatters it. The terrain picture draws one quad for a run of matching samples, or water colours when detail is on. A segment is drawn when one end is visible. `terrain_not_implemented()` is empty. `kingdoms-sim-map-terrain` checks these routines.

The path search's records, the grid cell `SearchCell`, the open-list node `SearchNode` and the search `PathSearch`, are in `search_records`; every map and movement routine that reads a path search uses them. Seat search lists, the sight bit under a view, a cell-by-cell path search, the open-list seed, the search grid, the sea-level byte and the shroud tint are in `search`. A full list ends the program and names the list. The seed resets and fills the shared open list. `path_heap.hpp` gives it the owner's node and heap spans. A cell names a node with a 16-bit index, so at most 65,536 nodes fit. Growing the usable capacity leaves both the free chain and the active order in place. The search's octant steps, rounded cell count, scaled distance, heading octant, crossed-axis test, touched bits and move cost by parity come from the shared path-search steps; the diagonal cost of 0x17, the expand limit from the map area and the probe budget of the map sides times twenty are this game's own. `kingdoms-sim-map-search` checks these routines against cases the original game computed.

A unit grid bucket carries both its highest point and the highest point of its
neighbourhood, followed by the edge flags and unit list. A plain aim reads
the neighbourhood height. Footprints, grades and aims all use `GridCell`.

The footprint, world rectangle and radius scans share the occupancy grid walk.
A bucket head and each following grid member use unit slots. A carrier's first
passenger and each following passenger use byte references relative to the
match unit array. Each passenger is tested even if its carrier is outside the
query.
