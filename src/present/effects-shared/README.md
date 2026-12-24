# Shared effect draws

The effect draws both games share, written onto a `scene::Frame`. A game
places each effect itself (where it sits, whether it is in sight, which
picture it shows) and hands the placed items here. The library appends the
draws. It does not step a particle, pick an explosion sequence, or walk a
game's own pools.

## Entry points

Namespace `oa::present::effects`, header
`include/oa/present/effects_shared/effects.hpp`.

- `dispatch_effects` appends each item in order. A pixel becomes a
  `pixel_square` and one `ParticleDraw`, so the two lists stay paired. A
  sprite becomes a `sprite`, or a `blended_sprite` when the item asks for a
  half mix. A flash becomes a `lit_sprite`. A fragment is not an item: the
  caller draws it in the same visit.
- `EffectItem` describes one placed effect. Left as it is, a picture is
  copied where its world place says, which is how Total Annihilation draws
  one. A game that mixes its effects says so on the item: a picture of a
  file of colours (`packed`), the palette an indexed one takes (`use`), a
  fade (`opacity`), a half mix (`half`), a picture that lies on the ground
  (`terrain_decal`), one with no place in the world (`in_world`) and one cut
  off where the map ends (`ends_with_map`).
  Kingdoms' battle hands its effect pictures and its wake and spray pixels
  over this way (`src/kingdoms/present/scene/src/frame.cpp`).
- `EffectTables` is where the games differ: a palette (null when the item's
  colour is already red, green and blue), the mark beside a 16-bit colour, and
  a span of styles (scale, opacity, soft). The caller works out a pixel's
  square, clips it and passes the rectangle.
- `beam_corners` is the four corners of a beam's quad. `draw_bolt_lines`
  is one step of a bolt as five parallel lines. `widen_4444` widens one
  4-4-4-4 texel. The software rasteriser and the card backend both call
  these, and each then draws in its own way.

## What this module does not hold

A game's own emission of these effects, and its view test and choice of
picture, stay with the game. So does an effect only one game has: the game
records it as the kinds above. So do the light, heat and water effects, and
the live and legacy particle readers.
