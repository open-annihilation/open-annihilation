# Online battle rules

Both games call `boneyards_data_verdict` before launching and reporting.
The profile resolver uses the game's own base id and override registry.
The file check names the first archive that needs repair. Total Annihilation
opens its online room with Enhanced Mode off. Kingdoms checks the rules
of the battle at both boundaries.

`boneyards-launch` and `boneyards-kingdoms-warroom` exercise the two callers.
