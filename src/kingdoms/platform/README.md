# Kingdoms services the game asks of the machine it runs on

Target `oa-kingdoms-platform`, namespace `oa::kingdoms::platform`.

The game's settings key is an in-memory option table. A missing
`InterfaceOptions\Language` plays as `english`. `RendererOptions\UseHardwareCursor`
defaults to off. `VisualOptions\UnitRedrawPct` is kept in 0..101, and
`UnitScale` and `ShadowScale` in 0..3. Those compares are signed, so a stored
value with the high bit set is below zero and becomes the low end of the range.
A yes/no option uses that same clamp from 0 to 1, and zero is no.

`option_rules` names the game flags, the two side choices (0 to 7, then 7 when
the result is above 3), `MonarchDeath` (0 to 1), `MultiTimeOutSecs` (30 to 150),
`FavoriteUnitsPerPlayer` (20 to 500), and the visual options
`InGameScreenWidth`, `InGameScreenHeight`, `DisplayDamageBars`, `AntiAlias`,
`DrawShadows`, `DoShading`, `PixelSamplingRate`, `MinimizeOnDeactivate`,
`BiLinearFilter` and `ScaleAll`. The fallback is the caller's own value.
`preference_entries` is the map a caller writes into the engine's preferences
file.

The performance counter is a monotonic tick count. Seconds are the counter
divided by its frequency. When the counter is absent, seconds come from the
file time.

An error, a failed check, a memory sample and a performance sample are lines
for the engine log and the crash report. No window is opened. The debug helper
library is not loaded; the crash report stands in for it.

The test `kingdoms-platform` checks the defaults, the counter, and those lines.
