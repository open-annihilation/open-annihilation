# Kingdoms sound

Target `oa-kingdoms-audio-sound`, header `oa/kingdoms/audio/sound.hpp`, namespace `oa::kingdoms::audio::sound`.

Two units.

`src/audio-01.cpp` is the order steps that were grouped beside sound. `not_implemented_order_steps()` is empty. Those steps are not sound, so they are not named here.

`src/audio-02.cpp` names `audio_report_init_failure` and `audio_play_positional`. Neither has a body. `not_implemented_playback()` returns those two names. It also publishes the values playback asks for. The device opens at 22050 Hz, 16 bits and 2 channels (`device_sample_rate`, `device_bits`, `device_channels`). It then plays `sounds\menubutton.wav` at volume 0, priority 0, pan 0 and flag 0, and leaves that wave playing for 200 ms (`startup_wave`, `startup_volume`, `startup_priority`, `startup_pan`, `startup_flag`, `startup_pause_ms`). `placed_level` gives the volume and pan of a sound at whole map coordinates. The sound is inside the view when `view_x <= x <= view_x + 16 * width` and `view_y <= z <= view_y + 16 * height`. Inside is level 127 and outside is level 64 (`volume_in_view`, `volume_outside_view`). Pan is `((x - 16 * (width / 2) - view_x) * 64) / (16 * width) + 64`, clamped to 0..127 (`pan_min`, `pan_max`). The width is halved before it is scaled.

`not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`kingdoms-audio-sound` prints the two names, checks that the list is those two, and checks that calling `not_implemented` ends the program and writes the name it was given. `kingdoms-audio-sound-01` checks the empty order-step list. `kingdoms-audio-sound-02` checks the two names, the published values, and worked cases of `placed_level`.
