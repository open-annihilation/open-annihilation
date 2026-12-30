# Kingdoms on-screen text

Target `oa-kingdoms-ui-text`, header `oa/kingdoms/ui/text.hpp`, namespace `oa::kingdoms::ui::text`.

The groups:

- The kerning table is `oa::formats::fnt::parse_kerning_table`. A caption's width is `oa::formats::fnt::layout_width`: glyph width, the size of the x origin, tracking or numeral tracking, then the pair. This library does not draw 1-bit characters.
- `text/startup.hpp` and `src/startup.cpp`. `text_draw_glyphs` draws a glyph run through the font handler, which the owner binds in `StartupHooks`. The font handler's own routines are in `text/fonts.hpp`.
- `text/fonts.hpp` and `src/fonts.cpp`. The handler holds `font_slot_count` fonts (`12`), `glyphs_per_font` glyphs each (`256`). The game starts with `default_font_file` (`Times New Roman (100B).gaf`). The shared line height is the height of glyph I plus two. One line from the handler is the height of glyph I. Each further line adds that height plus half of it. Loading a font reads the kerning table beside it and asks the picture handler for each frame. Drawing skips a space or a line break, then steps by the glyph's advance and the pair with the next character. Wrapping writes a newline over the last space that still fits.

- `text/modern_text.hpp` and `src/modern_text.cpp`. The text the installed fonts cannot draw. They hold the code page Windows-1252, so a text with any other character, and every word while the language shown needs it, is laid out a whole line at a time with the fonts that travel with the game and a pack's faces. `prepare` decides which fonts draw a text, `draw_box` keeps a caption whole in its box by drawing it smaller, then in more rows. The program gives the fonts and the painting (`Hooks`); without them the installed fonts draw everything. `kingdoms-ui-text-modern` checks both, and that no mark lies outside its box.

`gui_measure_font_text` measures pairs between characters. For alignment, `gui_draw_wrapped_text` also counts the pair with the end of the line. Captions default to centred on both axes. A style can pin either edge on each axis and wrap at spaces. Multiple wrapped lines use the wider spacing even for the first line. `kingdoms-ui-text-captions` checks both measurements and the ordered glyph pictures for each style, including exact fits and clipping.

`not_implemented` prints `not implemented:` and the name, then ends the program.

`kingdoms-ui-text` checks the default font, the slot count and the glyph count, checks the font handler against stored cases for loading, drawing, wrapping and measuring, checks the shared kerning section and a caption width, checks the digit ends 0 and 9 beside `/` and `:`, checks a kerning section that omits Tracking, and checks that a call ends the program and names what was called. `kingdoms-ui-text-font48-data` reads `fonts/font48.tdf` from the installation and checks tracking 2, numeral tracking 0, thirty pairs, He at -5, the later it at -3, ry at -9 and De at +1. It skips when the installation is absent.
