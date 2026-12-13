# What each Kingdoms builder can build

Build menus from `canbuild/<builder>/<unit>.tdf` and the Crusades Balance directory `canbuildcb/`. Each file is one grant. The menu lists the grants whose product is a loaded unit, smallest priority first. A missing menu section sorts as 9999999999. A menu section with no priority sorts as 1410065407. Equal priorities keep directory order.

Target `oa-kingdoms-data-defs-canbuild`, header `oa/kingdoms/data/defs_canbuild.hpp`, namespace `oa::kingdoms::data::defs_canbuild`.

`load_installed` reads one directory against a loaded unit table. `find_menu` looks a builder up by unit name. A unit that is not a builder is left out, even when it has a directory. A builder with no grants is present with an empty menu.
