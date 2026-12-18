# Kingdoms touch, gamepad and Steam Deck overlays

Kingdoms battle controls for a finger, a gamepad and the Steam Deck. The side
panel and the bottom bar stay where the match drew them. This layer asks the
shared touch HUD (`oa::ui::touch_hud`) to lay those controls out for
`Game::kingdoms`, and the shared pad map (`oa::ui::pad_controls`) what a
button does. The commands are the ones the match's key table already names.

Target `oa-kingdoms-ui-touch`, header `oa/kingdoms/ui/touch.hpp`, namespace
`oa::kingdoms::ui::touch`.

`refresh` chooses the screen. A finger on a window whose shorter side is under
460 points uses `oa_touch_phone`. Any other finger uses `oa_touch_tablet`. A
gamepad before a finger uses `oa_pad_hud`. A finger after the pad keeps the
touch screen and sets the pad badges. Places grow with the window from the
640 by 480 canvas, at most twice, by truncation. A control whose design column
is 400 or more stays against the right edge. A left-handed player mirrors
these controls and leaves the side panel on the right. SELECT and INFO are
not on the overlay. A pinch is recognised and does not zoom.

R1 opens the order ring at the pointer and R1's release gives the aimed order.
L1 opens the build ring. QUEUE and ADD are the shared latches (Shift). FORCE
is Ctrl. The groups grip holds the groups layer. B and Start are not taken.

The test `kingdoms-ui-touch-layouts` checks the places, the ring, the pad map
and the commands.
