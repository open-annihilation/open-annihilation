# The language a Kingdoms game shows

Kingdoms shows the shared registry's languages whose letters the game fonts
draw. The five it ships are English, Deutsch, Español, Français and Italiano.
A pack whose letters are in the code page adds another: its manifest's tag,
word and fallbacks, read by the shared pack reader, become a language this
run can choose with `--language`, the shared setting, or the options screen.
Fallbacks use the installation's wording. A pack that needs modern fonts is
not shown, because these fonts hold only the code page. Simplified Chinese
stays off the list for that reason. The shared setting
`open-annihilation.language` is the same setting Total Annihilation uses. A
choice Kingdoms does not show, such as zh-Hans, stays stored and is not the
language this run shows. A bare command-line word `english`, `french`,
`german`, `italian` or `spanish` decides the run, and `--language WORD` does
too, including a word a pack adds.

`resolve_run` is the one rule for that word. A change in Settings applies at
the next start. It does not retarget the running menus, the stored
`InterfaceOptions\Language` of this run, or the sound device.

Speech opens `sounds-<word>\<name>.WAV` when that file is installed and
`sounds\<name>.WAV` when it is not, one file at a time. The Speech line names
the language when any of its files play, and says the rest is English when
some fall back. English speech is the base `sounds` folder. There is no
`sounds-english` folder.

The exit menus show the shipped string `SURRENDER_BATTLE_TO_WINDOWS` from the
loaded wording, unless a language pack for this game names that id. A pack
that names only Total Annihilation is not offered. Pack text is stored in the
code page the menus draw. A letter with no code-page form, or text that is
not UTF-8, keeps that pack off the list and the start says why.
`cross_platform_caption` rewrites the word Windows the way it already does
for the button labels. A pack's speech line replaces the Speech row for its
language. Campaign names, unit names and battle messages ask the pack before
the installation table. A briefing under the pack's `files/` folder replaces
the installation's file of the same path.

Target `oa-kingdoms-ui-language`, header `oa/kingdoms/ui/language.hpp`,
namespace `oa::kingdoms::ui::language`.

The tests are `kingdoms-ui-language` and `kingdoms-ui-language-screens-data`.
The screens themselves are driven by `kingdoms-app-language-data`.
