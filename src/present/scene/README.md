# What a game tells the shared backends

The rules by which one game's pictures differ from another's.

Target `oa-present-scene` (headers only), header `oa/present/scene/render_profile.hpp`, type `oa::present::GameRenderProfile`.

Total Annihilation fills it in `src/app/ta_render_profile.cpp`, and its runtime hands it out with `Runtime::render_profile` and `Runtime::picture_colours`. Kingdoms does not fill it yet.

## What belongs here

A member is here when two games answer it differently and a shared backend reads the answer. Three kinds of fact are left out:

- what every game does alike, such as how a model is projected, how far its shadow falls or that a shadow takes half the light: a constant of the backend that draws it;
- what differs from draw to draw, such as whether a unit is lit, casts a shadow or is under construction: a field of the draw;
- what the player chooses, such as the fog's edges: a setting.

A member arrives with the first backend that reads it.

## What a game fills

`colours`, with a palette for every `PictureUse`. It is asked for one kind of picture in one colour set. The set is the one the planner chose for the draw. It is neither the owner nor the team's colour: a game whose sides each have a palette numbers its palettes, and a captured or scenery model keeps the one it names. A game with one palette returns the same tables for every use and set.

`ColourTables` may leave a table out: without `shade` a lit model is drawn unlit, without `light` no explosion flashes, and without `gray` ground out of sight is drawn as it is (`write_gray_palette`).

`model` is the light and its scale. Left alone there is no light, so a game with lit models sets it. `fog.unexplored` is the colour of ground never seen, black when left alone.

The game owns the profile and everything it points to, for as long as a match draws with it. It changes them only between frames.
