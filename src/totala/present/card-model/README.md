# Model instances on the card

`oa/present/card_model.hpp` writes the piece records and vertex lists for
a posed Total Annihilation model. It also draws a unit frame for comparison
with the card. The angle table, point placement, mesh and texture sampling
belong to [the shared GPU world](../../../present/gpu-world/README.md).
The card rotation and face texture tests there exercise both sides.
