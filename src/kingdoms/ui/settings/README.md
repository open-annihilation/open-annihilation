# Kingdoms' Settings pages

Target `oa-kingdoms-ui-settings`. Headers `oa/kingdoms/ui/settings/pages.hpp` and
`oa/kingdoms/ui/settings/interface_words.hpp`. The types stay in `oa::ui::settings`,
beside the profile both games share
([src/ui/settings](../../../ui/settings/README.md)).

`KingdomsPages` builds the Games and Mods pages the engine's
[settings dialog](../../../ui/engine-settings/README.md#the-dialog) did not have.
The game holds one and hands its rows to the layer through
`GameSurface::registered_pages`
([src/kingdoms/app](../../app/README.md),
`src/kingdoms/app/src/runtime_game_surface.cpp`).
Every row has a name and a hint. A folder is a hint, never a name. A button
leaves a `PageRequest`, which the game carries out. OK stores the chosen mod's
folder. The row's own key is never stored.

The shared profile still holds what the game hands over as fields:
`own_key_prefix`, `profile_renderers`, `read_profile_settings` and
`move_old_profile_settings`. `ModChoices` in `oa/ui/settings/settings.hpp` is
what the Mods page is told.

`interface_words.hpp` is the English list oa-tool joins into the catalogue.
The words are the ones the pages show.

The test `ui-settings` is `oa-ui-settings-test`. It is given
`languages/interface.tdf` and checks the pages, the profile and the catalogue.
