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
  sprite becomes a `sprite`. A flash becomes a `lit_sprite`. A fragment is
  not an item: the caller draws it in the same visit.
- `EffectTables` is where the games differ: a palette (null when the item's
  colour is already red, green and blue), the mark beside a 16-bit colour, and
  a span of styles (scale, opacity, soft). The caller works out a pixel's
  square, clips it and passes the rectangle.
- `beam_corners` is the four corners of a beam's quad. `draw_bolt_lines`
  is one step of a bolt as five parallel lines. `widen_4444` widens one
  4-4-4-4 texel. The software rasteriser and the card backend both call
  these, and each then draws in its own way.

## What this module does not hold

Kingdoms' own emission of these effects, spell rings, hail, lightning
subdivision and the effect grid stay with their games. So do the light,
heat and water effects, and the live and legacy particle readers.
