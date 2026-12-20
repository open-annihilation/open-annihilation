# Kingdoms sound

Target `oa-kingdoms-audio-sound`, header `oa/kingdoms/audio/sound.hpp`, namespace `oa::kingdoms::audio::sound`.

The sound units share the match records and device services.

`src/audio-01.cpp` is the order steps that were grouped beside sound. `not_implemented_order_steps()` is empty. Those steps are not sound, so they are not named here.

`src/audio-02.cpp` opens the sound device, plays one sound at a map position, plays a sound named in the key table, and loads a wave through the sound handler.

`audio_report_init_failure` asks the device for 22050 Hz, 16 bits and 2 channels (`device_sample_rate`, `device_bits`, `device_channels`) with the match window. When the device opens, music starts and the failed mark is left as it was. When the open returns 0, the failed mark is set and a notice is shown. The title is the text for `GENERIC_ERROR_TITLE`. The body is the text for `SOUND_INIT_ERROR_MESSAGE` followed by the device error. The device that opens also plays `sounds\menubutton.wav` at volume 0, priority 0, pan 0 and flag 0, and leaves that wave playing for 200 ms (`startup_wave`, `startup_volume`, `startup_priority`, `startup_pan`, `startup_flag`, `startup_pause_ms`).

`audio_play_positional` plays the sample stored for a sound index when the gate's two fields are set, the device has not failed, `map_plot_cell` finds the cell in the supplied plots, and the periodic seat can see the cell. The volume and pan come from `placed_level` on the high half of the position, and the sample plays once.

`placed_level` gives that volume and pan at whole map coordinates. The sound is inside the view when `view_x <= x <= view_x + 16 * width` and `view_y <= z <= view_y + 16 * height`. Inside is level 127 and outside is level 64 (`volume_in_view`, `volume_outside_view`). Pan is `((x - 16 * (width / 2) - view_x) * 64) / (16 * width) + 64`, clamped to 0..127 (`pan_min`, `pan_max`). The width is halved before it is scaled. Products, sums and differences wrap at 32 bits. Comparisons are signed and division rounds toward zero. After the visibility check, a scaled width of zero ends the program.

`play_named_at` asks `find_sound` for the index and plays it. The lookup skips blank keys and ignores the case of A through Z. A key filling its 32 bytes continues into the next row until a zero byte. A missing name is registered, and the index registration returns is played, including 0.

`load_handler_wave` returns -1 when no handler is installed. Otherwise the handler loads the wave.

`not_implemented` prints `not implemented:` and the name it is given, then ends the program. An unset playback call does the same.

`kingdoms-audio-sound` prints the pending routines and checks that calling `not_implemented` ends the program and writes the name it was given. `kingdoms-audio-sound-01` checks the empty order-step list. `kingdoms-audio-sound-02` checks the published values, `placed_level`, a placed sound, a named sound, a handler load, and the shared device calls those routines meet.

## Match and interface sounds

`src/audio-03.cpp` releases the match's sound handles, stops voices on a working device and plays the side's under-attack warning and the monarch alarm. The two deadlines are separate signed millisecond clocks. The side sets its delay in seconds. The alarm waits fifteen seconds.

`audio_store_sound_category` selects a class without regard to case. Within a class, `audio_play_weighted_category_sound` matches the event exactly and uses the first pool on a miss. A nonempty pool consumes one random draw. The caller supplies space for one weight per choice. The first play of a deferred choice registers its file, releases the file name and caches the index, even when it is zero.

`SoundHandler` applies the shared channel operations of `oa/audio/game_audio.hpp` to the original's record, and the application's `GameSound` applies them through `ChannelRegistry`. `SoundHandler` owns the text for one `KingdomsSoundHandler`. Keep it with the record from `construct` through `destroy`. Set the prefix through `names[record.prefix]` and the device through `record.loader`. Names are compared without regard to case across all 128 channels before the first free channel is claimed. The last release clears the name and sample. The stream stores a version and byte count followed by the bare name, with a space after each item and a final newline. A name must fit in 255 bytes when read.

`kingdoms-audio-sound-03` checks match cleanup, warnings, pool selection and registration, channel use counts, playback and stream records. `SoundHooks` supplies the device, unit and side lookup, registration and match playback services. Missing services stop execution when needed.

## Match and unit sounds

`src/audio-04.cpp` prepares a fresh `WaveDevice` and its shared mixer. `audio_available_voices` counts the channels still available to unit and map sounds. `audio_wave_out_device_count` saves the output count and the first readable volume, or all ones if no output answers. `audio_init_wave_device` sets the limit to eight voices, starts the serial at one and clears the 32 slots with idle priority four. `audio_free_sample_record` releases the sample through the mixer unless startup failed.

`audio_play_world_sound` plays a slot at centre pan. `audio_play_named_sound` looks up the key and registers a miss before trying playback. Both use the same gate and playback calls as placed sounds.

`audio_play_positional_sound` takes the script's resolved unit. Priority 7 plays at full volume without a unit and repeats when bit 5 is set. Other priorities require the periodic seat to see the unit. Priorities 0 and 1 also need the unit on screen and room for another voice. The caller supplies the unit sight query, on-screen identifiers and active mixer.

`kingdoms-audio-sound-04` checks device writes, output queries, sample release, gate and lookup order, unit sight, voice limits and the level, pan and repeat flag sent to the device.

## Pending shared routines

`not_implemented_playback()` lists four routines awaiting assignment.

| Routine | Owner | Required behaviour |
| --- | --- | --- |
| `find_sound` | Shared audio registry | Search the caller’s rows up to the signed count. Both `Registry::find` and Kingdoms need the cross-row comparison described above. |
| `play_sample` | Shared mixer | Accept level and pan from 0 to 127. Track the sample that owns each voice. Release its copy on collection, on stop and when the sample is released. |
| `mixer_evict_oldest_voice` | Shared mixer | Protect every nonzero repeat flag. Choose the lowest priority strictly below the request, then the oldest voice at that priority. |
| `open_device` | Shared mixer | Store the window even on a second open, which returns 0. On success load the startup wave. If present, play it as described above, wait, stop all voices and unload it. |
