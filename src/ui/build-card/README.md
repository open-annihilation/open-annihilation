# Build card

`oa-ui-build-card` (`oa/ui/build_card.hpp`) lays out the card that shows
beside the build picture under the pointer while
[Build cards](../../../docs/settings.md#build-cards) is on, for both games:

- `lay_out` breaks the unit's name, its description, its costs and its build
  time into lines no wider than the card may be, at the widths the caller's
  font gives. A line breaks at a space, or between two characters where a word
  alone is too wide, so languages written without spaces break too.
- `place` finds the card's corner: beside the picture, inside the area it may
  cover, and never over the picture. Where no side has room there is no place,
  and the caller draws no card.
- `time_text` writes a build time as minutes and seconds.

The module draws nothing. Total Annihilation draws the card in
`src/totala/app/runtime_build_card.cpp`, and Kingdoms in
`src/kingdoms/app/src/runtime_build_card.cpp`.
