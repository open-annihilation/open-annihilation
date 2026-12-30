# Game text in the modern fonts

Game text as the player sees it: the 8-bit code page read as Unicode and
written back, which characters a game font can draw, and lines in the modern
fonts with the size, outline, shadow and background the player's Language
settings choose. A line can be broken into rows, laid on 8-bit or RGB pixels
and reduced to a palette. The shared interface kit, Settings, the photo
captions and Total Annihilation's screens use it; Kingdoms reaches it through
the kit.

Target `oa-present-game-text`, namespace `oa::present`. The application
installs the hooks that reach the fonts; without them nothing here draws a
modern glyph.

| Header | What it holds |
| --- | --- |
| `oa/present/game_text.hpp` | The code page, the runs a line splits into, the rows, the glyph hooks and the drawing. |
| `oa/present/game_text/text_style.hpp` | `TextStyle`, the record of the player's Language settings. |

`present-game-text` checks all of it.
