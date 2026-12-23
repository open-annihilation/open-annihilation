# app/games

The table of the games `open-annihilation` can start. Each game's app
module registers its start with `oa_add_game_start`
([cmake/OaGameStarts.cmake](../../../cmake/OaGameStarts.cmake)): its id, the
words `--game` takes for it, the function that starts it, the unit limits
it gives the setting both games share, and the hooks that find its folder and
its mod before it starts. This module
writes `oa::app::registered_game_starts()` from those registrations and links
the libraries that hold each start and its hooks. The program asks the table, through
[game_starts.hpp](../shell/include/oa/app/shell/game_starts.hpp), for the game
that `--game` names.

It is the one module that names every game. Its tier in
[tiers.txt](../../../tools/layout/tiers.txt) is `composition`: it may link
any game's module, and no library may link it. Only the program does.
