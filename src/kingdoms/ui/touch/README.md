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
battle window, the row of groups, the label MONARCH for the centre control,
the help lines that differ from Total Annihilation's, the phone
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
against the right edge. A left-handed player mirrors these controls beside
the side panel, so none lies on it or on the minimap over it. The match keeps
both at the right; the controls would follow them to the left
(`View::panel_left`). SELECT and INFO are not on the overlay.

Nothing lies over the build buttons. The places end above one row of them, so
a selection moves no button, and `View::floor`, the top of the rows that show,
lifts the lower buttons of the tablet and the pad over more rows. The phone's
places end above two.

A button is drawn pressed under a finger or the mouse and acts on the lift,
with the sound of the engine's other buttons; one that slides off it takes the
press back. QUEUE, ADD, x5 and FORCE are down as long as the finger is. A
button held for the player's hold delay shows its help instead. A finger on
the match's own panels is the battle's, as the mouse is (`View::on_panel`). On the battlefield the
shared recogniser (`oa::ui::touch_gestures`) reads it, as in Total
Annihilation: a tap clicks, a drag draws the box, and a finger held for the
player's hold delay opens the order ring on its lift, with nothing pressed
before, so the selection stays. A wedge gives its order at the held point, the
hub queues that one order, and a press outside, Escape, a gamepad's B or the
mouse's second button closes the ring. While a building waits for its site a
hold sets it down and a drag carries its outline. `Decision::steps` holds what
the battle does for a gesture, and the game runs them in order. Two fingers
are told apart, so QUEUE held by one counts for the other's tap.

Two fingers move the map and zoom it about their middle, and a tap of both is
CLEAR. One finger's drag moves the map where the player's setting has it so
(`View::drag_scrolls`), as it does on a phone unless the player chose the box.
The map goes on for a moment after two fingers let it go. The game does both
through the match's one camera, so a pinch zooms where the wheel does and
keeps its limits, in a turned view as well.

The groups 1 to 9 each have a chip once they hold a unit: a tap selects the
group, or adds it with ADD, and a hold stores the selection in it. STORE takes
the lowest free one. The game tells the overlay the counts (`set_groups`).

`tick` runs once a frame. It gives what comes due with no event: a hold and
the map's coast. While a finger was the last pointer the battle's own is drawn
only under one that rests on the battlefield (`hides_pointer`).

SPEED opens Slower and Faster beside it, and CHAT the chat line. A phone has
both in MENU's sheet, and MORE opens the order ring in the middle for the
orders its rail has no room for; such a ring arms the order for the next tap.
The mouse presses every button once the overlay shows. In the ring, SPECIAL
readies the special weapon and attacks with it, and INFO is grey: Kingdoms has
no unit information panel.

R1 opens the order ring at the pointer and R1's release gives the aimed order.
L1 opens the build ring with the selected builder's own buttons
(`set_build`), six to a page and with the portraits the match drew. L1's
release, or A or a click, presses the aimed button where the match shows it:
a builder's building is carried to its site and the ring closes, a factory's
joins its queue and the ring stays, and the mouse's second button takes one
off. PREV and NEXT turn the page. QUEUE and ADD are the shared latches (Shift). FORCE
is Ctrl. The groups grip holds the groups layer, where the D-pad is the groups
1 to 4 and the face buttons 5 to 8: a tap selects, a hold stores. The layer's
ring has all nine, and the one under the pointer is selected as the layer
ends. B and Start are otherwise not taken, but for B while a ring or a sheet
is open.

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
lies over the build buttons, the side panel or the minimap, the ring's twelve items and its area, a finger's
gestures, the map's motion, the buttons' lift, help and sound, the nine
groups, the build ring and its portraits, the sheets, the mouse, the pad map,
View's tap and layers, and the commands. `native-kingdoms-touch-overlays`
plays battles with all of them, the phone's in a window of a phone's size, and
`native-kingdoms-touch-map` moves and zooms the map, stores and selects the
nine groups and builds from the ring at 1024x768 and 852x393.
