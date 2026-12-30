# Graphics packs

[Playing with graphics packs](playing-with-graphics-packs.md) shows how to
install a pack, see it in battle, turn it off and remove it.

The standard an author reads is
[the graphics pack standard](../mods/graphics-pack-standard.md). It is the
one copy of the rules. This note records where the shared fields are read.

`supportedGames` and `requiredExpansions` are read by
`oa::formats::content_needs::read_content_needs`. A mod, a map pack, a
language pack and a graphics pack call that function. The graphics pack
cannot link the data layer, so the reader is a format, and the data
packages publish the same function.

`iron-plague` is an expansion of `kingdoms`. A pack may require it. It is
not a base-game id.

The worked Kingdoms examples in the standard are names from the base game's
archives. A separate example is marked as needing Iron Plague.

A pack supplies one covering picture for a map. Pictures per tile are not
part of this format. A map whose covering picture fits at no scale keeps
its classic terrain. The size rule is in the standard, and the terrain
store follows that rule. A pack whose `supportedGames` are not the game in
play is not drawn.
