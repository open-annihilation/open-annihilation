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
battle window, the label MONARCH for the centre control, the phone
rail's orders (move, attack, patrol, guard, stop, heal) and the phone menu's
items, which leave out photo mode. `command_for` gives the rail's commands by
the same slots.

Target `oa-kingdoms-ui-touch`, header `oa/kingdoms/ui/touch.hpp`, namespace
`oa::kingdoms::ui::touch`.

`refresh` chooses the screen. A finger on a phone's window uses
`oa_touch_phone` and any other finger `oa_touch_tablet`. The game says which
it is (`View::phone`), by the window's size in points: the battle's frame is
at least 640 by 480 and says nothing of the window. A gamepad before a finger
uses `oa_pad_hud`. A finger after the pad keeps the touch screen and sets the
pad badges. Places grow with the frame from the 640 by 480 canvas, at most
twice, by truncation. A control whose design column is 400 or more stays
against the right edge. A left-handed player mirrors these controls and
leaves the side panel on the right. SELECT and INFO are not on the overlay. A
pinch is recognised and does not zoom.

Nothing lies over the build buttons. The places end above one row of them, so
a selection moves no button, and `View::floor`, the top of the rows that show,
lifts the lower buttons of the tablet and the pad over more rows. The phone's
places end above two.

A finger that lands on a button presses it, and one on the match's own panels
is the battle's, as the mouse is (`View::on_panel`). On the battlefield the
shared recogniser (`oa::ui::touch_gestures`) reads it, as in Total
Annihilation: a tap clicks, a drag draws the box, and a finger held for the
player's hold delay opens the order ring on its lift, with nothing pressed
before, so the selection stays. A wedge gives its order at the held point, the
hub queues that one order, and a press outside, Escape, a gamepad's B or the
mouse's second button closes the ring. While a building waits for its site a
hold sets it down and a drag carries its outline. `Decision::steps` holds what
the battle does for a gesture, and the game runs them in order. Two fingers
are told apart, so QUEUE held by one counts for the other's tap.

SPEED opens Slower and Faster beside it, and CHAT the chat line. A phone has
both in MENU's sheet, and MORE opens the order ring in the middle for the
orders its rail has no room for; such a ring arms the order for the next tap.
The mouse presses every button once the overlay shows. In the ring, SPECIAL
readies the special weapon and attacks with it, and INFO is grey: Kingdoms has
no unit information panel.

R1 opens the order ring at the pointer and R1's release gives the aimed order.
L1 opens the build ring. QUEUE and ADD are the shared latches (Shift). FORCE
is Ctrl. The groups grip holds the groups layer. B and Start are not taken,
but for B while a finger's ring or a sheet is open.

View holds the groups layer, or the game layer on a pad whose grips were used,
and its tap is unit info. `pad_action` says what a button means before `on_pad`
acts on it, so a screen over the battle can take it first: the game offers it
to the keys panel, as Total Annihilation does.

The labels are drawn in the interface's language, from the catalogue the
engine's own words come from.

The test `kingdoms-ui-touch-labels` paints the tablet, the phone, their
sheets and rings, and the pad's screen with its order ring in the bundled fonts, in English and
in each language of `languages/interface.tdf`, and requires that every button
and every order shows its whole word.

The test `kingdoms-ui-touch-layouts` checks every place of the three
screens, in order and in both hands, with its label, the regions, that none
lies over the build buttons, the ring's twelve items and its area, a finger's
gestures, the sheets, the mouse, the pad map, View's tap and layers, and the
commands. `native-kingdoms-touch-overlays` plays battles with all of them, the
phone's in a window of a phone's size.
