# Kingdoms map features in a battle

Target `oa-kingdoms-sim-features`, header `oa/kingdoms/sim/features.hpp`, namespace `oa::kingdoms::sim::features`.

A Kingdoms feature-animation record is `feature_anim_bytes` long, 96 bytes. `OA_KINGDOMS_FEATURE_ANIM_COUNT` of those records fill the block the match allocates. A link that ends a list is `feature_link_none`: all ones in the 16-bit link, and all ones in the 32-bit head.

The next link is the record's first 16-bit field and the previous link is the field after it.

The three heads are fields of the match. `active_list` is `KingdomsGame.feature_index`: a taken slot is linked there. `settled_list` is `KingdomsGame.feature_slot`: a slot that has stopped is linked there. `free_list` is `KingdomsGame.feature_extra`: a removed slot is linked back there. The free head is an unsigned word. A move reads and writes it as a signed index.

No routine of this module is declared. `pool_not_implemented` is empty, and `not_implemented_routines()` returns it. `not_implemented` prints `not implemented:` and a name, then ends the program.

`kingdoms-sim-features` prints that empty list and the parameters, checks the record size, the link and the three heads, and checks that `not_implemented` ends the program and names what it was given.

The feature-animation record is not a pinned record of its own. This module supplies its size, the link that ends a list and the three heads.
