# Kingdoms on-screen text

Target `oa-kingdoms-ui-text`, header `oa/kingdoms/ui/text.hpp`, namespace `oa::kingdoms::ui::text`.

Four groups, each with a header, a source, and a test. None of them declares a routine. The routines that keep the twelve font slots are not named yet.

- `text/kerning.hpp` and `src/text-01.cpp`. The kerning table is `oa::formats::fnt::parse_kerning_table`. A caption's width is `oa::formats::fnt::layout_width`: glyph width, the size of the x origin, tracking or numeral tracking, then the pair. The 1-bit character raster is `oa::present::draw_font_text`. That function takes raw pixels and font bytes. It sits in the present library. K3.L21 moves it where both games can call it, and this library waits for that move.
- `text/screens.hpp` and `src/text-02.cpp`. The build menu, animated controls, the cursor restore, and the online login are other screens.
- `text/startup.hpp` and `src/text-03.cpp`. Startup uses the directory and the default font. The calls that forward to the handler are not named yet.
- `text/fonts.hpp` and `src/text-04.cpp`. The handler holds `font_slot_count` fonts (`12`), `glyphs_per_font` glyphs each (`256`). Startup joins `font_directory` (`Fonts\`) in front of `default_font_file` (`Times New Roman (100B).gaf`) and selects that slot. The shared line height is the height of glyph I plus two. One line from the handler is the height of glyph I. Each further line adds that height plus half of it. That rule waits for a name.

`not_implemented_routines` is empty on every group. `not_implemented` prints `not implemented:` and the name, then ends the program.

`kingdoms-ui-text` prints how many routines have no body yet, checks that every group is empty, checks the directory, the default font, the slot count and the glyph count, checks the shared kerning section and a caption width, checks the digit ends 0 and 9 beside `/` and `:`, checks a kerning section that omits Tracking, and checks that a call ends the program and names what was called. `kingdoms-ui-text-font48-data` reads `fonts/font48.tdf` from the installation and checks tracking 2, numeral tracking 0, thirty pairs, He at -5, the later it at -3, ry at -9 and De at +1. It skips when the installation is absent.
