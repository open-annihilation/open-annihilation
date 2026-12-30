# Layered pictures for Kingdoms menu backgrounds and icons

A TSF file is TDF text. Each top-level section is one sequence. `Looping` is
true only when its value is 1. `Frame0`, `Frame1`, and so on are taken while
each name is present; a gap stops the run, and the frames stay in index order.
Each frame has `Delay` (default 0) and `Layer0`, `Layer1`, and so on, the same
way. A layer has `AnchorX` and `AnchorY` (default 0), `XColor` (default 246)
and `Filename`, kept to 254 characters.

The text is read by the shared TDF reader. A section with more than 4096
children, or a frame with more than 256, is refused. A text that is not TDF
is refused with the TDF reader's description.

Target `oa-formats-tsf`, header `oa/formats/tsf.hpp`, namespace `oa::formats::tsf`.

The test `formats-tsf` checks the reader. `kingdoms-tsf-sweep-data` reads the
five picture lists in a Kingdoms installation.
