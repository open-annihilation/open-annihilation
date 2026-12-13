# Kingdoms sound

Target `oa-kingdoms-audio-sound`, header `oa/kingdoms/audio/sound.hpp`, namespace `oa::kingdoms::audio::sound`.

Two units.

`src/audio-01.cpp` is the order steps that were grouped beside sound. `not_implemented_order_steps()` is empty. Those steps are not sound, so they are not named here.

`src/audio-02.cpp` opens the sound device, plays one sound at a map position, plays a sound named in the key table, and loads a wave through the sound handler. `not_implemented_playback()` is empty.

`audio_report_init_failure` asks the device for 22050 Hz, 16 bits and 2 channels (`device_sample_rate`, `device_bits`, `device_channels`) with the match window. When the device opens, music starts and the failed mark is left as it was. When the open returns 0, the failed mark is set and a notice is shown. The title is the text for `GENERIC_ERROR_TITLE`. The body is the text for `SOUND_INIT_ERROR_MESSAGE` followed by the device error. The device that opens also plays `sounds\menubutton.wav` at volume 0, priority 0, pan 0 and flag 0, and leaves that wave playing for 200 ms (`startup_wave`, `startup_volume`, `startup_priority`, `startup_pan`, `startup_flag`, `startup_pause_ms`).

`audio_play_positional` plays the sample stored for a sound index when the gate's two fields are set, the device has not failed, the cell is on the map, and the periodic seat can see the cell. The volume and pan come from `placed_level` on the high half of the position, and the sample plays once.

`placed_level` gives that volume and pan at whole map coordinates. The sound is inside the view when `view_x <= x <= view_x + 16 * width` and `view_y <= z <= view_y + 16 * height`. Inside is level 127 and outside is level 64 (`volume_in_view`, `volume_outside_view`). Pan is `((x - 16 * (width / 2) - view_x) * 64) / (16 * width) + 64`, clamped to 0..127 (`pan_min`, `pan_max`). The width is halved before it is scaled.

`play_named_at` finds the name in the key table, skipping a blank key and ignoring the case of A through Z, and plays that index. A missing name is registered, and the index registration returns is played, including 0.

`load_handler_wave` returns -1 when no handler is installed. Otherwise the handler loads the wave.

`not_implemented` prints `not implemented:` and the name it is given, then ends the program. An unset playback call does the same.

`kingdoms-audio-sound` prints the empty list and checks that calling `not_implemented` ends the program and writes the name it was given. `kingdoms-audio-sound-01` checks the empty order-step list. `kingdoms-audio-sound-02` checks the published values, `placed_level`, a placed sound, a named sound, a handler load, and the shared device calls those routines meet.
