# The live picture of a Kingdoms battle

Target `oa-kingdoms-present-live`, header `oa/kingdoms/present/live.hpp`, namespace `oa::kingdoms::present::live`.

The battle's view, its angles, its zoom and its reset are the shared battle camera's. This module holds only the refusal when the machine cannot draw the live picture, the empty frame allowance, and the turned picture's unit tests over the shared camera's projection, counted from the map's corner: `footprint_hit`, `screen_unit`, `report_unit_screens` and `write_order_cell`. The pose is not stored with the match, and turning it does not change the match digest.

While the camera rests on the classic projection, a frame may differ from the reference only where `frame_allowance` lists a pixel. That list is empty.

The battle draws the top-down view with the shared card scene and does not turn it, so the native tests of a turned battle are registered but disabled until that scene has a camera. What follows describes the turned view they hold.

Full 3D is drawn when a graphics device passes the shared Full 3D check. Without that device the battle says "Full 3D needs graphics support this machine does not have. The classic view is used." and draws the classic view. The decision is the device, so a release build can still turn the picture when the device is there.

With the camera turned, the pointer pick, the selection box, an order's ground cell, the minimap rectangle and edge scrolling follow the turned projection. Legacy 3D is not offered as a Kingdoms picture. A 3D mode other than Full 3D still draws through the legacy device path.

`kingdoms-present-live` checks the refusal, the empty allowance and the unit tests over a projection. The native checks drive a Kingdoms battle. `kingdoms-present-live-picture-base`, `kingdoms-present-live-picture-ground` and `kingdoms-present-live-picture-tall` each pin one rectangle of a turned battle: the tower base on a slope, the hill the units stand on, and a tower whose classic anchor is just above the window. `kingdoms-present-live-picture-pick` clicks that tower after the ground under it has been lowered. `kingdoms-present-live-picture-tap` taps an arrow key three times in a tilted and zoomed view, which moves three cells as it does in the classic view, and once at the map's edge, which moves one. These five keep the dummy video driver, so the CPU depth picture runs them on a machine with no graphics device.
