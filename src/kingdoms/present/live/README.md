# The live picture of a Kingdoms battle

Target `oa-kingdoms-present-live`, header `oa/kingdoms/present/live.hpp`, namespace `oa::kingdoms::present::live`.

The angles, the zoom and the reset are the shared live camera. Kingdoms keeps a pose for the battle picture and passes that picture's focus and screen as arguments. The pose is not stored with the match, and turning it does not change the match digest. Reset view restores the classic projection.

The battle reaches that camera through the shared actions `pointer.camera-orbit`, `camera.zoom-in`, `camera.zoom-out`, `camera.classic-view` and `camera.unlocked`. The default chords are Alt and a drag, the wheel, Alt+R and Alt+U. A keys.tdf binding for the same key the battle already looks up wins, and the camera action does not run. Alt plus a letter has no keys.tdf code, so those chords still run.

While the camera rests on the classic projection, a frame may differ from the reference only where `frame_allowance` lists a pixel. That list is empty.

Full 3D is drawn when a graphics device passes the shared Full 3D check. Without that device the battle says "Full 3D needs graphics support this machine does not have. The classic view is used." and draws the classic view. The decision is the device, so a release build can still turn the picture when the device is there.

With the camera turned, the pointer pick, the selection box, an order's ground cell, the minimap rectangle and edge scrolling follow the turned projection. Legacy 3D is not offered as a Kingdoms picture. A 3D mode other than Full 3D still draws through the legacy device path.

`kingdoms-present-live` checks the shared actions, the turned pick and the empty allowance. The native checks drive a Kingdoms battle. `kingdoms-present-live-picture-base`, `kingdoms-present-live-picture-ground` and `kingdoms-present-live-picture-tall` each pin one rectangle of a turned battle: the tower base on a slope, the hill the units stand on, and a tower whose classic anchor is just above the window. `kingdoms-present-live-picture-pick` clicks that tower after the ground under it has been lowered. These four keep the dummy video driver, so the CPU depth picture runs them on a machine with no graphics device.
