# Renderer seam

The path from a prepared frame to the renderer that draws it. A game asks
for a picture and a setting. The seam admits a registered renderer that can
honour the setting, or refuses it and keeps the classic view. Presentation
reads the frame. It does not write the simulation, a saved game, or a random
stream.

The software picture and the low-memory floor are unchanged. The seam
allocates nothing when a frame is drawn. The original art stays the picture
a refused setting falls back to.

## Entry points

Namespace `oa::present::renderer`, header `include/oa/present/renderer.hpp`,
library `oa-present-renderer`.

- `Capabilities` is what a renderer claims: the card, the battlefield on the
  card, the turned view, depth, programmable materials, heat distortion and
  the optional lights. Each claim stands on its own. Drawing on the card
  does not imply programmable materials.
- `Setting` is what a picture is asked to honour. `none` asks only to draw
  the picture.
- `Hooks` is the registration: a context pointer, then capabilities,
  creating resources, resizing, drawing and teardown. A null operation is
  skipped. A null create keeps no resources and counts as success.
- `Session` holds one classic registration and one live registration. Only
  the picture that is drawing holds resources. `admit` refuses a picture
  that is missing, that lacks the capability, or whose resources do not
  come up, and the classic picture is brought back. `draw` calls that
  picture's draw and does not itself run the prepared frame.
- `through` is how a frame is handed over. The prepared frame runs inside
  the admitted picture's draw. A picture that is not admitted does not run
  the frame.
- `engine_session` is the registration the game's classic and live pictures
  share. The classic picture claims nothing extra. The live picture claims
  the card, the battlefield, the turned view, depth, heat and effects, and
  not programmable materials. Neither picture keeps resources of its own
  here: the card and the processor keep the resources they already had.

The session is for the thread that draws.
