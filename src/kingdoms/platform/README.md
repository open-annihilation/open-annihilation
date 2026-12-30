# Kingdoms services the game asks of the machine it runs on

Target `oa-kingdoms-platform`, namespace `oa::kingdoms::platform`.

The game's settings key is an in-memory option table. Names match without
regard to letter case. A preference key is `section\name`. The other game's
setting keys are `section|name`, and the engine's own keys are dotted, so one
preferences file can hold both.

A missing `InterfaceOptions\Language`, an empty one, or one of 64 bytes or
more plays as `english`. A shorter name is kept. `IPAddress`, `GameName` and
`GamePassword` accept 16 bytes, counting the terminating zero; `PlayerName`
accepts 17, where releases up to 0.9.13 read a name of 16 letters as missing;
`FavoriteUser` and `FavoriteCampaign` accept 256. A longer text is missing
and plays as the caller's fallback. An empty text that was stored is empty.
`RendererOptions\UseHardwareCursor` defaults to off. A missing `GameSpeed`
plays as 10, and a missing `AllowCreon` plays as 1. Every other missing
dword plays as the caller's own value, and that value is not clamped.

`option_rules` names the game flags, the two side choices (0 to 7, then 7 when
the result is above 3), `MonarchDeath` (0 to 1), `MultiTimeOutSecs` (30 to 150),
`FavoriteUnitsPerPlayer` (20 to 1500), the visual options, `ConsoleOptions\NoShake`,
the interface flags and ranges (`TextScrollTime` and `MaxTextLines` 0 to 20,
`ScrollSpeed` 1 to 64, `GameSpeed` 0 to 20), `MusicOn`, `MusicVolume` (0 to 127),
`SoundVolume` (0 to 64), `SoundMode` and `SpeechFXOn`. Compares are signed, so a
stored value with the high bit set is below zero and becomes the low end of the
range. A yes/no option uses that same clamp from 0 to 1, and zero is no.

The last rule is the flag whose section is "Game" joined to "Options" and whose
name is "corpse", "allowed", "frozen", "bluefire" and "reloadtime" joined. A
mission script's own value is an exact dword under `Mission Scripts`, and the
script names it. `preference_entries` is the map a caller writes into the
engine's preferences file.

The performance counter is a monotonic tick count. Seconds are the counter
divided by its frequency. When the counter is absent, seconds come from the
file time.

An error, a failed check, a memory sample and a performance sample each make a
line for the engine log and the crash report. No window is opened.

The test `kingdoms-platform` checks the defaults, the option rules, the counter
and those lines.
