# Kingdoms sound

Target `oa-kingdoms-audio-sound`, header `oa/kingdoms/audio/sound.hpp`, namespace `oa::kingdoms::audio::sound`.

Two units. Neither declares a routine.

`src/audio-01.cpp` is the order steps that were grouped beside sound. `not_implemented_order_steps()` is empty. Those steps are not sound, so they are not declared here.

`src/audio-02.cpp` publishes the values playback asks for. The device opens at 22050 Hz, 16 bits and 2 channels (`device_sample_rate`, `device_bits`, `device_channels`). It then plays `sounds\menubutton.wav` at volume 0, priority 0, pan 0 and flag 0, and leaves that wave playing for 200 ms (`startup_wave`, `startup_volume`, `startup_priority`, `startup_pan`, `startup_flag`, `startup_pause_ms`). A sound inside the view is level 127 and a sound outside it is level 64 (`volume_in_view`, `volume_outside_view`). Pan is clamped to 0..127 (`pan_min`, `pan_max`). `not_implemented_playback()` is empty.

`not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`kingdoms-audio-sound` prints how many routines have no body yet, checks that the list is empty, checks the published values, and checks that calling `not_implemented` ends the program and writes the name it was given. `kingdoms-audio-sound-01` checks the empty order-step list. `kingdoms-audio-sound-02` checks the empty playback list and the published values.
