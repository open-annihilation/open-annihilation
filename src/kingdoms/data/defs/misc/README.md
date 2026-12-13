# Kingdoms definitions that belong to no other group

God timing, the colour the renderer treats as clear, the music the menus play, the commands named for each key, and the sentences shown before the game data loads.

Target `oa-kingdoms-data-defs-misc`, header `oa/kingdoms/data/defs_misc.hpp`, namespace `oa::kingdoms::data::defs_misc`.

`read_god_schedule` keeps a chance and a window in seconds when every number is zero or positive. Minutes become seconds, truncated toward zero, and the low 32 bits are kept. A missing file, a missing timing section, or a negative number leaves the window closed. `god_appearance_second` then either rolls that chance or, with the window closed, the built-in rule: one game in ten waits between 30 and 60 minutes, and the rest have no timed appearance. Each roll divides by 32768 and truncates toward zero. The chance is widened to double before it is multiplied by 10000, and the scaled draw is compared with that product as a double.

`read_render_settings` stores the clear colour. A missing file or a missing render section leaves it at 0. A render section with no colour field stores 5.

`read_interface_music` splits the track list on spaces, commas, semicolons, tabs and line breaks. Each piece is one byte. At most 255 characters of the field are kept. The list lives in a 32-byte field, so at most 31 numbers are stored.

`read_key_commands` reads a custom-keys section. A loose keys file is the one to pass when it has that section; otherwise pass the copy under the game data. Only names the game already has a key for are stored, and an empty value leaves the built-in command. Two keys share the name `XCHAR_A6`, so both receive that line.

`read_early_message` looks up a language name in the matching section. A missing file, section or language returns the built-in English sentence. The built-in disc sentence does not include the "TA:" the shipped file adds.

The test `kingdoms-data-defs-misc` checks those rules on small texts. `kingdoms-data-defs-misc-data` checks the installed files and skips without `OA_KINGDOMS_GAME_DIR`.
