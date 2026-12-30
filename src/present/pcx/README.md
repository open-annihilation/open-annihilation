# 8-bit PCX pictures

Reads and writes the 8-bit PCX pictures of backgrounds, palettes and
screenshots, and writes a large 8-bit BMP strip by strip, through a stream the
caller gives. The online client's pages and Total Annihilation's screens and
captures use it.

Target `oa-present-pcx`, header `oa/present/pcx.hpp`, namespace `oa::present`.

`present-pcx` checks made-up pictures; `present-pcx-data` decodes every PCX
picture of the installed game and encodes it again.
