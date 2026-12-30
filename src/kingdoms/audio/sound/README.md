# Kingdoms sound

Target `oa-kingdoms-audio-sound`, header `oa/kingdoms/audio/sound.hpp`, namespace `oa::kingdoms::audio::sound`.

The sound units share the match records and device services.

`src/playback.cpp` asks for the sound device, plays one sound at a map position and plays a sound named in the key table.

`audio_report_init_failure` asks the device for 22050 Hz, 16 bits and 2 channels (`device_sample_rate`, `device_bits`, `device_channels`) with the match window. When the device opens, music starts and the failed mark is left as it was. When the open returns 0, the failed mark is set and a notice is shown. The title is the text for `GENERIC_ERROR_TITLE`. The body is the text for `SOUND_INIT_ERROR_MESSAGE` followed by the device error. The device that opens also plays `sounds\menubutton.wav` at volume 0, priority 0, pan 0 and flag 0, and leaves that wave playing for 200 ms (`startup_wave`, `startup_volume`, `startup_priority`, `startup_pan`, `startup_flag`, `startup_pause_ms`). The application does not call this routine: `GameSound` in `src/kingdoms/app` opens the device, plays no startup wave and shows no notice when the open fails.

`audio_play_positional` plays the sample stored for a sound index when the gate's two fields are set, the device has not failed, `map_plot_cell` finds the cell in the supplied plots, and the periodic seat can see the cell. The volume and pan come from `placed_level` on the high half of the position, and the sample plays once.

`placed_level` gives that volume and pan at whole map coordinates. The sound is inside the view when `view_x <= x <= view_x + 16 * width` and `view_y <= z <= view_y + 16 * height`. Inside is level 127 and outside is level 64 (`volume_in_view`, `volume_outside_view`). Pan is `((x - 16 * (width / 2) - view_x) * 64) / (16 * width) + 64`, clamped to 0..127 (`pan_min`, `pan_max`). The width is halved before it is scaled. Products, sums and differences wrap at 32 bits. Comparisons are signed and division rounds toward zero. After the visibility check, a scaled width of zero ends the program.

`play_named_at` asks `find_sound` for the index and plays it. The lookup skips blank keys and ignores the case of A through Z. The match binds `oa::audio::game_audio::find_sound_key`, which ends a key at its 32 bytes even without a zero byte. A missing name is registered, and the index registration returns is played, including 0.

`not_implemented` prints `not implemented:` and the name it is given, then ends the program. An unset playback call does the same.

`kingdoms-audio-sound` checks that calling `not_implemented` ends the program and writes the name it was given. `kingdoms-audio-sound-02` checks the published values, `placed_level`, a placed sound, a named sound, and the shared device calls those routines meet.

## Match and interface sounds

`src/channels.cpp` releases the match's sound handles, stops voices on a working device and plays the side's under-attack warning and the monarch alarm. The two deadlines are separate signed millisecond clocks. The side sets its delay in seconds. The alarm waits fifteen seconds.

`audio_store_sound_category` selects a class without regard to case. Within a class, `audio_play_weighted_category_sound` matches the event exactly and uses the first pool on a miss. A nonempty pool consumes one random draw. The caller supplies space for one weight per choice. The first play of a deferred choice registers its file, releases the file name and caches the index, even when it is zero.

The application's `GameSound` applies the shared channel operations of `oa/audio/game_audio.hpp` through `ChannelRegistry`.

`kingdoms-audio-sound-03` checks match cleanup, warnings, pool selection, registration and playback. `SoundHooks` supplies the device, unit and side lookup, registration and match playback services. Missing services stop execution when needed.

## Match and unit sounds

`audio_available_voices` (`src/world.cpp`) counts the channels still available to unit and map sounds.

`audio_play_world_sound` plays a slot at centre pan. `audio_play_named_sound` looks up the key and registers a miss before trying playback. Both use the same gate and playback calls as placed sounds.

`audio_play_positional_sound` takes the script's resolved unit. Priority 7 plays at full volume without a unit and repeats when bit 5 is set. Other priorities require the periodic seat to see the unit. Priorities 0 and 1 also need the unit on screen and room for another voice. The caller supplies the unit sight query, on-screen identifiers and active mixer.

`kingdoms-audio-sound-04` checks the gate and lookup order, unit sight, voice limits and the level, pan and repeat flag sent to the device.

## Calls the match supplies

`find_sound` is `oa::audio::game_audio::find_sound_key` over the match's rows. `play_sample` is `GameSound::play`, which starts a voice of the shared mixer with a level and pan from 0 to 127. When every voice is busy, the mixer stops the oldest voice of the lowest priority below the request and never a repeating one; without such a voice the new sound is dropped (`wave_device_voice_rules`).
