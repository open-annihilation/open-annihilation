# Kingdoms interface and renderer records

Controls, the interface object, picture and sound handlers, parsed image
files, the movie player, and the renderer objects. These records belong to
Kingdoms. They are separate from the records in `src/totala/core`. This module does
not include that game. The tests include both games' headers and link both.

`ui.h` compiles as C11 and as C++20. In C++ the types live in
`namespace oa::kingdoms`. The struct tags carry a Kingdoms prefix, so one
program can include both games' records. `ui.hpp` includes `ui.h`.
Target `oa-kingdoms-core-ui` is header-only.

Every object is packed. Each object's size and each field's offset are
pinned. A reference to another record is a 32-bit slot, so the object size
is the same on a 32-bit and a 64-bit host. An object that has calls keeps one
32-bit slot for them. The engine does not call through that table, so the
table itself is not a record here.

A control whose bytes are the window record is that record. A larger control
begins with it, and the fields past the window are named. An edit box's text
is a reference to a buffer of 0x80 bytes. A grid cell is 0x14 bytes. A parsed
image, sequence, frame and layer pin the known prefix, including the first
entry where the entries are inline. The archive surface size is the known
span. Text, font, input, brush and cursor handlers begin with the calls slot,
and the rest of each allocation is one block.

| Record | Size |
|---|---|
| `KingdomsWindow` | `0x79`; dialog, panel, gadget, button, group box and the other window-sized controls |
| `KingdomsCheckBox` | `0x7d` |
| `KingdomsDockBar` | `0xb2` |
| `KingdomsEditBox` | `0x8d` |
| `KingdomsGridBox` | `0xad` |
| `KingdomsIWindow` | `0x9a`; `KingdomsIWnd` is `0xa3` |
| `KingdomsSlider` | `0x95` |
| `KingdomsListBox` | `0x98` |
| `KingdomsProgress` | `0x86` |
| `KingdomsStageButton` | `0x81` |
| `KingdomsPageControl` | `0x8d` |
| `KingdomsSingleEdit` | `0xc6` |
| `KingdomsUi` | `0x38` |
| `KingdomsFireSurface` | `0x1e011` |
| `KingdomsImageHandler` | `0x4600c` |
| `KingdomsHapiSurface` | `0x1a50`, the known span |
| `KingdomsSoundHandler` | `0x60c` |
| `KingdomsGafFile` | `0x18` |
| `KingdomsMoviePlayer` | `0x1c` |
| `KingdomsSoftwareBackend` | `0x23c`; the wide-integer software renderer is the same size |
| `KingdomsCardBackend` | `0x8b`, the windowed card renderer |
| `KingdomsFullScreenBackend` | `0x1fc` |
| `KingdomsRendererFactory` | `0x24` |

A '?' at the start of a comment marks a tentative name.

Tests `kingdoms-core-ui-c` and `kingdoms-core-ui-cpp` include both games'
core headers and check the sizes and a handful of field bytes.
