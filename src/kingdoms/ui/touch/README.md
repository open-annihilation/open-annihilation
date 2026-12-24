# Kingdoms touch, gamepad and Steam Deck overlays

Kingdoms battle controls for a finger, a gamepad and the Steam Deck. The side
panel and the bottom bar stay where the match drew them. This layer gives
the shared touch HUD (`oa::ui::touch_hud`) Kingdoms' `HudProfile` and asks it
to lay the controls out, and asks the shared pad map
(`oa::ui::pad_controls`) what a button does. The commands are the ones the
match's key table already names.

The profile is `hud_profile` in `src/touch.cpp`, and `refresh` sets it on the
overlay's viewport and state. It holds the flow map's three screens as a
design table (canvas 640 by 480, anchored column 400, largest scale twice),
the order ring's twelve items (move, patrol, attack, special, heal, load,
stop, info, type, unload, cloak, guard), which may open anywhere on the
battle window, the label MONARCH for the centre control, and the phone
rail's orders (move, attack, patrol, guard, stop, heal). `command_for` gives
the rail's commands by the same slots.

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

View holds the groups layer, or the game layer on a pad whose grips were used,
and its tap is unit info. `pad_action` says what a button means before `on_pad`
acts on it, so a screen over the battle can take it first: the game offers it
to the keys panel, as Total Annihilation does.

The labels are drawn in the interface's language, from the catalogue the
engine's own words come from.

The test `kingdoms-ui-touch-labels` paints the tablet, the phone
and the pad's screen with its order ring in the bundled fonts, in English and
in each language of `languages/interface.tdf`, and requires that every button
and every order shows its whole word.

The test `kingdoms-ui-touch-layouts` checks every place of the three
screens, in order and in both hands, with its label, the regions, the ring's
twelve items and its area, the pad map, View's tap and layers, and the commands.
