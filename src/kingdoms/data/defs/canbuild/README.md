# What each Kingdoms builder can build

Both settings use `canbuild/<builder>/<unit>.tdf`. Crusades Balance changes the unit table. Each file grants one loaded product. An unreadable file or missing menu section gives priority 9999999999. A menu section without a priority gives 1410065407.

Smaller priorities come first. From the last entry down, compare each entry with every earlier one in reverse order and swap when strictly smaller. Equal priorities can change places.

Target `oa-kingdoms-data-defs-canbuild`, header `oa/kingdoms/data/defs_canbuild.hpp`, namespace `oa::kingdoms::data::defs_canbuild`.

`load_installed` includes builders with empty menus and rejects more than 32 loaded grants per builder. `find_menu` looks up a builder by name. `apply_menus` writes counts to the definitions. Immobile builders with grants lose guard and, if armed, their first weapon capability. The lists stay in `MenuTable`.
