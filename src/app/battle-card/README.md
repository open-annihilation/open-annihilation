# Battle card

`oa-app-battle-card` (`oa::app::battle_card`) draws a battle seen from above on
the graphics card, for every game. `BattleCard` holds what a run needs for it:
the card's executor, the target of the battle's picture, the map's ground laid
out on the card, and the target Enhanced anti-aliasing draws through. The
drawing itself is the shared [card scene](../../present/card-scene/README.md).

1. `open` takes the window's renderer and tests that it can draw the scene.
   `open_offscreen` takes SDL's software renderer, for a run with no window.
2. `draw` takes a `CardView`: the planned `scene::Frame`, the game's
   `GameRenderProfile`, the camera and the samples a pixel. It lays the ground
   out at a match's first picture, which `CardView::match` tells it by. A
   turned view's picture is laid down in the same place (`drawn`, `kept`).
3. `picture` is the texture to show, `read_back` copies it into memory, and
   `counts` says what was drawn.
4. `close` gives everything back before the renderer goes.

`CardStop` says why nothing was drawn, and the caller draws with Software.
`CardPort` is the same card behind functions, for a battle that runs with a
window or without one (`offscreen_port`).

Kingdoms draws through its window and `CardPort`; the
[fixture](../tests/fixture-game/README.md) opens a `BattleCard` on its window's
renderer. A build without the platform layer has no card, and `open` says so.
