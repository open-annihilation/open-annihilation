# Online battle rules

Both games call `boneyards_data_verdict` before launching and reporting.
The profile resolver uses the game's own base id and override registry.
The file check names the first archive that needs repair. Each game hands in
its own sentences (`DataWords`): Total Annihilation's are in
`boneyards_words.hpp`, Kingdoms' in the War Room's `warroom.cpp`. Total
Annihilation opens its online room with Enhanced Mode off. Kingdoms checks
the rules at the launch and as the battle begins, and judges its reports on
the rules it began with.

`boneyards-launch` and `boneyards-kingdoms-warroom` exercise the two callers.
