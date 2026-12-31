# Difficulty Names

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ai.difficulty-names` |
| Games | Total Annihilation |
| Area | AI (`ai`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned, and each machine, for its own view. |
| Parameters | 1 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

The three difficulties carry different names. By default Easy and Hard swap places: the game's first difficulty, which 3.1c calls Easy, is called Hard, and the third is called Easy. The game settings and saved-game labels, the computer player's plan selection, its report and the campaign mission's schema choice follow the new names. A difficulty button shows the names its menu file gives it, so a mod that renames the difficulties names them in its own menu files too.

![The in-game Game Settings of one skirmish played on the first difficulty: off, Difficulty reads Easy; on, it reads Hard](images/ai.difficulty-names.png)

In the original game, 3.1c cannot open its skirmish setup without its game disc; its menu file names the three positions Easy, Medium and Hard. The original game as patched by a mod that swaps the names shows them in the swapped order, from the mod's own menu file:

![The original game patched by a mod, skirmish setup: the difficulty button reads Hard with its first lamp lit, Medium with the second and Easy with the third](images/ai.difficulty-names-original.png)

## Configuration example

```yaml
hacks:
  ai.difficulty-names: true   # difficulty 0 is Hard, 1 is Medium, 2 is Easy
```

```yaml
hacks:
  ai.difficulty-names: [easy, hard, medium]   # difficulty 1 takes the Hard names, difficulty 2 the Medium names
```

## Details

### Behaviour

The game keeps its difficulty as a number: 0, 1 or 2. 3.1c names each number from fixed tables: the keywords of the computer player's `plan` lines (`easy`, `medium`, `hard`), the upper-case labels of the AI weight report (`EASY`, `MEDIUM`, `HARD`), the labels the menus show (`Easy`, `Medium`, `Hard`) and the `Type` a campaign mission's schema carries.

With the hack on, `names[i]` is the name difficulty `i` carries in every one of these tables. The list holds each name once.

- **Menus:** the in-game menu's Game Settings and the save and load dialogs show the name the difficulty carries. A difficulty button (the skirmish setup's, the single-player campaign menu's and the in-game Restart panel's) lights the lamp of the difficulty's number and shows the text its menu file gives that position, as in 3.1c. 3.1c's own menu files read Easy, Medium, Hard, so under them the skirmish setup's button reads Easy on difficulty 0 while Game Settings reads Hard. A mod that renames the difficulties writes the names into its menu files in its own order, Hard, Medium, Easy for the default swap.
- **AI plan lines:** a `plan` line of an AI script applies when it names the keyword the game's difficulty carries, or `any`. So with the default swap, lines under `plan hard` apply on difficulty 0. The console's AI plan directive follows the same rule.
- **AI weight report:** the report labels the difficulty with its upper-case name.
- **Brain levels:** a brain level's `difficulty` (`easy`, `medium` or `hard`) names the difficulty that carries that name, so a `hard` level plays the difficulty the menus call Hard and earns its income. A setup's difficulty picks a brain's level by the same names. See [3.2 Levels](../../brains/oabrain-standard.md#32-levels).
- **Campaign schemas:** a campaign mission picks the `Schema N` block whose `Type` is the name the difficulty carries. When no schema has it, the fallback keeps 3.1c's order by number (0 tries 0, 1, 2; 1 tries 1, 0, 2; 2 tries 2, 1, 0), and each number tries the name it carries. Skirmish and multiplayer schemas (`Network 1` to `Network 4`) are not affected.

The difficulty number itself does not change. Everything keyed on the number, such as the income scaling of [ai.income-multipliers](ai.income-multipliers.md) and the difficulty stored in a saved game, stays by number. The built-in player's own words (`--brain-levels easy`, a launch's `difficulty`) and a brain's `game.difficulty` and `me.difficulty` name the number by 3.1c's names. A game saved under a profile shows the profile's names when it is loaded with the same profile.

### Baseline (3.1c)

Difficulty 0 is Easy, 1 is Medium and 2 is Hard in every table. The `baseline` preset, `[easy, medium, hard]`, plays exactly as 3.1c.

### Network play

The machine that hosts a computer player chooses its plan lines by the keyword, and each machine shows the names in its own menus. Every machine must load the same list: the hack is part of the profile hash the machines compare.

### Interactions

- [ai.income-multipliers](ai.income-multipliers.md) indexes its lists by difficulty number, so a profile that swaps the names writes those lists in the swapped order.

### Implementation notes

- The rules record is `AiDifficultyNames` (`rules.ai.difficulty_names.names`) in `src/data/match-rules/include/oa/data/match_rules/records.inc`. `difficulty_name_index` in `src/data/match-rules/include/oa/data/match_rules/difficulty_names.hpp` turns a difficulty number into the position of its name in 3.1c's tables, and `difficulty_with_name` turns a name back into the number that carries it.
- Callers: `apply_script` in `src/totala/sim/ai/src/computer_knowledge.cpp` (plan lines), `src/totala/sim/ai/src/computer_report.cpp` (weight report), `ai_plan` in `src/totala/ui/console/src/commands.cpp`, `src/totala/ui/frontend-state/src/skirmish_ui.cpp`, `src/totala/ui/frontend/ingame_menu.cpp`, `src/totala/ui/frontend/savegame_dialogs.cpp`, `src/totala/ui/campaign/single_player.cpp` and `find_matching_schema` in `src/totala/data/campaign/src/campaign_file.cpp`.
- The application hands the profile's record to the menus and the campaign through `Runtime::difficulty_names` in `src/totala/app/runtime_skirmish_host.cpp`.
- A brain level's word becomes its number in `level_difficulty` (`src/totala/app/brain_seats.cpp`), which every seat, setup and battle room reads a level's difficulty through.
- Tests: ctest `ai-computer-player` (`test_difficulty_names`), `data-match-rules`, `app-brain-seats`, `app-brain-check-data` (a brain level under Ridge's names and income), `campaign-file`, `ui-console`, `frontend-skirmish-ui`, `ui-frontend-options` (in-game menu and save dialog cases), `data-mod-profile` and `match-computer-build` (`computer_rules_through_the_match`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ai.difficulty-names`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ai.difficulty-names: true` | On, every parameter at its default. |
| `ai.difficulty-names: {names: [hard, medium, easy]}` | On, the parameters named set and the rest at their defaults. |
| `ai.difficulty-names: {preset: baseline}` | On, starting from a preset; parameters named beside `preset` replace its values. |
| `ai.difficulty-names: [hard, medium, easy]` | On, the shorthand: a bare value sets `names`. |
| `ai.difficulty-names: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `names` | `list<enum>` | - | `easy`, `medium`, `hard`; no item twice | 3 | `[easy, medium, hard]` | `[hard, medium, easy]` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

| Preset | Values |
| --- | --- |
| `baseline` | `{names: [easy, medium, hard]}` |

`baseline` sets every parameter to its 3.1c value: the hack is on and plays as 3.1c.

### Shorthand

The hack has one parameter, so a bare value sets `names`: `ai.difficulty-names: [hard, medium, easy]` is `ai.difficulty-names: {names: [hard, medium, easy]}`.

### Every parameter at its default

```yaml
hacks:
  ai.difficulty-names:
    names: [hard, medium, easy]
```
<!-- END GENERATED: schema -->
