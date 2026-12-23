# Renderer seam

The path from a prepared frame to the renderer that draws it. A game
registers a picture and asks for a setting. The seam admits a registered
renderer that can honour the setting, or refuses it and keeps the classic
view. Presentation reads the frame. It does not write the simulation, a
saved game, or a random stream.

The module holds no constants for a particular game's pictures. The game
registers each picture's own draw, with that picture's state as the
context, and passes a frame the seam does not read. The software picture
and the low-memory floor are unchanged. The original art stays the picture
a refused setting falls back to.

## Entry points

Namespace `oa::present::renderer`, header `include/oa/present/renderer.hpp`,
library `oa-present-renderer`.

- `Capabilities` is what a renderer claims. Each claim stands on its own.
  Drawing on the card does not imply programmable materials. A game's
  built-in renderers use this as the one table of what they can do.
- `Setting` is what a picture is asked to honour. `none` asks only to draw
  the picture.
- `Hooks` is the registration: a context pointer, then capabilities,
  creating resources, resizing, drawing and teardown. A null operation is
  skipped. A null create keeps no resources and counts as success. The draw
  is that picture's own draw.
- `Session` holds one classic registration and one live registration. A
  game with two pictures for one path replaces the registration; there is
  no third slot. Only the picture that is drawing holds resources. `admit`
  refuses a picture that is missing, that lacks the capability, or whose
  resources do not come up, and the classic picture is brought back.
  `claims` reads a registration without changing which picture draws.
  `draw` calls that picture's draw and does not itself run the prepared
  frame.
- `present` admits a picture on the engine session and draws a prepared
  frame. A view of no size does not resize the session. The seam does not
  read the frame.
- `engine_session` is the session the game's pictures share. Nothing is
  registered until the game registers it.

The session is for the thread that draws.

## What this game draws through it

The app registers four pictures
([renderer_picture.hpp](../../app/shell/include/oa/app/shell/renderer_picture.hpp)):

- Software and Hardware 2D enter the classic picture. The draw is the world
  bands. The context is the band drawer, and the prepared frame holds the
  `BandInputs` and the thread pool.
- While Legacy 3D or Full 3D draws the battlefield on the card, the
  executor is the classic picture. The context is the executor, and the
  prepared frame holds the card frame and its target.
- Legacy 3D and Full 3D enter the live picture. The draw is that renderer's
  own `render`. The context is its card context, and the prepared frame
  holds the arguments of `render`. The two live pictures are not registered
  together: switching replaces the live slot. They differ where their rows
  differ, including `turned_on_card`.

## What it does not draw

The megamap, the fog passes, the HUD, the far view, `compose_overlay`, and
the rest of the presentation outside those four pictures stay where they
are. The seam does not read them. Kingdoms registers only the
card's battlefield, the second of them
([src/kingdoms/app](../../kingdoms/app/README.md)).
