# Total Annihilation's announcements and music

What Total Annihilation says and when its music plays, over the shared mixer and
CD player of [src/audio](../../audio/README.md).

## Unit announcements

`oa-audio-unit-announcements`. Unit announcements are queued only for the viewpoint player's units whose owner
is allowed to announce; the viewpoint is the player the match views, which
"+View" moves. While the novelty voice "+Sing" toggles is on, an
announcement whose sound plays plays the first of the gates' two novelty
sounds on the first 30-tick window of every eight and the second on the
other seven, instead of the unit's own sound: 3.1c's honk and sing, or the
two a mod profile names (`AnnouncementPresentationGates::novelty_sounds`).
The caption stays the unit's own, and every gate that keeps a unit's own
sound silent keeps the novelty sound silent. Categories use a fixed descriptor table: the queue
suppresses a duplicate category, orders its eight records by priority, and
drops slot seven when full. `gamedata/SOUND.TDF` maps the unit FBI
`SoundCategory` to one or more direct sound names. Presentation uses the game's
15-bit `rand()` scaling, priority/volume gates, unit text flag, speech-mode bit,
and per-category cooldown in 30 Hz ticks. The selected name is resolved beneath
`sounds` and handed to the SDL player's direct-resource boundary, bypassing the
ALLSOUND registry as the game does.

## Music

`oa-audio-music-session`. `music_session` holds the game-side
music events: startup, main menu (kind 4), game loading (calm), teardown, the
per-frame mood update fed by local hits (+1) and kills (+5), ARMOPT pause, the
CDPlay/CDStop/MusicMode console commands and the MUSIC.GUI transport. The
mood counts real time, 30 ticks a second, through pauses and menus.

Open Annihilation deliberately resets the entire music mood at the start of
each match. In 3.1c, leaving a match during battle music can keep the next
match calm even in a fight. Here each match starts calm with a fresh activity
ring and warm-up, so combat can trigger battle music again.
