# Content needs

One reader for `supportedGames` and `requiredExpansions`. A mod, a map pack,
a language pack and a graphics pack all call it, so the same field gets the
same answer and the same refusal.

The reader is a format (`oa::formats::content_needs`, library
`oa-formats-content-needs`) because a graphics pack cannot link the data
layer. `oa::data::content_bundles` publishes the same functions under its
own namespace, and those calls are this function.

An omitted `supportedGames` means `totala`, except a language pack, which
means every base game. `games_when_omitted` answers that for a manifest and
for a registry's catalogue entry alike. `requires.base` of `ta-3.1c` reads as `totala` and
`tak-30bb` reads as `kingdoms`. `iron-plague` is an expansion of `kingdoms`,
not a base game.
