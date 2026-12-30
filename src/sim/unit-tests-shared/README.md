# Mission commands and unit eligibility

`oa/sim/unit_tests_shared/script.hpp` walks a mission's parallel rows and
placed units with `find_script_unit`. The caller supplies the identifier and
type name of a row. Failed placements are skipped. A search after a unit
starts at the next row and never wraps.

`run_unit_script` passes each nonempty comma-separated command to the game's
letter handler with an `ArgumentReader` over that token. Keep any coordinates
that persist between commands in the caller. The first failed field stops
the scan without changing that field or the rest. The number policy supplies
the decimal and integer readers. Both `DecimalNumbers` and Kingdoms'
`OrderArguments` use the same bounded field scans. A decimal retains 24
significant digits and consumes an exponent marker and sign even when the
exponent has no digits. For example, `1e- 5` supplies both 1 and 5. Integer
fields keep the low 32 bits. After leading whitespace, a command of 256 bytes or more
is shortened to 255 bytes with `LongCommand::truncate` (Total Annihilation)
or ignored through the next comma with `LongCommand::skip` (Kingdoms).
The handler reports whether the order needs a final selection command or
manages selection itself. A line with no such orders leaves selection alone.

`oa/sim/unit_tests_shared.hpp` tests repair reach and pickup clearance
on the caller's eligibility records. The caller decodes capability bits,
occupancy and seat permissions. Repair compares whole heights and includes
the depth limit. Pickup compares the top in 16.16 units strictly above sea
level. Neither test changes the units.

`sim-unit-rules` uses a different row layout, unit stride, command alphabet
and number grammar. It also checks the decimal reader and the boundaries
for repair and loading. The mission and match tests exercise the game bindings.
