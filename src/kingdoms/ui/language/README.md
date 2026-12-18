# The language a Kingdoms game shows

Kingdoms shows the shared registry's built-in languages whose letters the
game fonts draw: English, Deutsch, Español, Français and Italiano. Simplified
Chinese stays off that list until a pack exists. The shared setting
`open-annihilation.language` is the same setting Total Annihilation uses. A
choice Kingdoms does not show, such as zh-Hans, stays stored and is not the
language this run shows. A bare command-line word `english`, `french`,
`german`, `italian` or `spanish` decides the run.

`resolve_run` is the one rule for that word. A change in Settings applies at
the next start. It does not retarget the running menus, the stored
`InterfaceOptions\Language` of this run, or the sound device.

Speech opens `sounds-<word>\<name>.WAV` when that file is installed and
`sounds\<name>.WAV` when it is not, one file at a time. The Speech line names
the language when any of its files play, and says the rest is English when
some fall back. English speech is the base `sounds` folder. There is no
`sounds-english` folder.

The exit menus show the shipped string `SURRENDER_BATTLE_TO_WINDOWS` from the
loaded wording. `cross_platform_caption` rewrites the word Windows the way it
already does for the button labels.

Target `oa-kingdoms-ui-language`, header `oa/kingdoms/ui/language.hpp`,
namespace `oa::kingdoms::ui::language`.

The tests are `kingdoms-ui-language` and `kingdoms-ui-language-screens-data`.
The screens themselves are driven by `kingdoms-app-language-data`.
