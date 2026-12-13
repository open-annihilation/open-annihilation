# Kingdoms building sites

Target `oa-kingdoms-sim-construction`, header `oa/kingdoms/sim/construction.hpp`, namespace `oa::kingdoms::sim::construction`.

A click while a building is being placed plays a sound for the site under the pointer. `build_order_mode` is the value of `KingdomsGame.order_mode` during that click. `placement_accepted` is the bit of `KingdomsGame.command_flags` that says the site was accepted. A clear bit plays `refused_site_sound` (`notoktobuild`) and leaves the command word unchanged. A set bit plays `accepted_site_sound` (`oktobuild`) and asks the player's builders to place the building. Either sound is played at `site_sound_volume` (127, the top of the 0 to 127 loudness), with `site_sound_priority` and `site_sound_flag`. A zero flag leaves that voice free for another sound to replace.

The same click, while the order mode is the resting mode and the command word allows it, can open a page of the battle display. The page and the settings byte that gate also reads are not named here.

This library declares no routine. `src/sim-build-01.cpp` (`construction/site_click.hpp`) registers none. `site_click_not_implemented` is empty, and `not_implemented_routines()` returns it. `not_implemented` prints `not implemented:` and a name, then ends the program.

`kingdoms-sim-construction` prints that empty list and the site-click values, checks the order mode, the accepted bit and the two sounds, checks that the order mode and the command word are fields of the match, and checks that `not_implemented` ends the program and names what it was given.
