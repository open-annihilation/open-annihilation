# Card copies facts

`oa::base::card_copies` counts the bytes of picture and geometry the
renderers copy to the graphics card (`sent`) and read back from it
(`taken`). Each place that copies adds its bytes as it does: the pages and
targets of the card's executor, the tiles of the scaled world, the window's
textures, the battle's picture, the effects' layer and the turned view's
buffers. A cleared texture's first bytes and a check's single pixel are not
counted. The bench clears both counts as its span begins and prints them as
its COPIED line.

The counts are relaxed atomics, one add a copy. On a 32-bit system they
wrap past 4 GiB.
