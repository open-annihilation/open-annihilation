# Kingdoms message boxes

`oa-kingdoms-ui-screens-dialogs` supplies three modal screens through
`oa/kingdoms/ui/screens_dialogs.hpp`. In `oa::kingdoms::ui::screens_dialogs`,
`Screen::open` takes a `Request` for `ok`, `okcancel` or `yesno`. The frontend
opens the installed panel, centres it in the play area in phase 3 or in the
whole view otherwise, and fills in the message and help text. An unknown
text id is shown as written. Requests for either disc, update results or
registration key errors leave the caller on its current screen. The missing
expansion notice belongs to the main menu.

A running screen can supply a question through `Launch::messages`. Between
frames the app passes the active screen id to `next`. Return true with the
request filled in to suspend that desktop. The box darkens a copy of the
current picture, keeping the original intact until dismissal.
Keep the answer context alive until dismissal. A button delivers the
destination and choice once, before close releases the cursor hold and
restores drawing, dialog counts and keyboard focus. The app retains the
underlying menu, including a pause menu if one was already open. Campaign
and battle room content belong to their respective screens.

The desktop binds its children to the screen's live `KingdomsMesgBox`.
OK returns 1, Cancel 2, Yes 4 and No 8. Neither label answers the question.
Enter and Escape press and release the named button at its top left.
They sound as a pointer click does, through the device of the menu under the box.
Letter shortcuts use the first character returned by the catalogue.
The English table has `MESG_BOX_No`, but the box asks for `MESG_BOX_NO`.
The lookup returns the identifier itself, so M selects No.

A startup preview uses the same path through `--input-events`, for example

```json
{"dialog":"yesno","message":"Continue?","language":"english","steps":[]}
```

`kingdoms-ui-screens-dialogs` checks notifications, discarded requests,
file errors and label states. `kingdoms-ui-screens-dialogs-data` checks
installed panels, placement, language, wrapped text and the lifetime of a box.
`kingdoms-app-dialogs-data` exercises the controls, mouse capture, keys and
focus. It checks the English table separately from the supplied shortcut
initials and compares the active menu picture before, during and after a
question. It also enters skirmish setup through Play the Machine, supplies
an OK notice from the active room and checks the room resumes even when the
pointer stays still. Run the test program with `--capture DIRECTORY` to write
that frame as `ok.k16`.
