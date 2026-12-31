# ATM Amount

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `console.atm-amount` |
| Games | Total Annihilation and Kingdoms |
| Area | Console (`console`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 1 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Sets how much metal and energy the `+ATM` cheat gives. The default fills any storage at once; 3.1c gives 1000 of each.

![The resource bar of a base-game skirmish with storage for 3000 metal and 7000 energy: before +ATM, 1005 and 1103; off, +ATM adds 1000 of each; on, it fills both storages](images/console.atm-amount.png)

The original game, 3.1c, adds 1000 of each, as Open Annihilation does with the hack off:

![The 3.1c resource bar before and a moment after +ATM: metal 10287 to 11292 and energy 10936 to 12074, 1000 of each plus a few seconds' income](images/console.atm-amount-original.png)

![Kingdoms, a few seconds after a player with about 2600 of 5000 mana typed +atm. Left, Kingdoms 4.0BB: the store is full, 5000 of 5000. Right, Open Annihilation with the hack on: 3650 of 5000](images/console.atm-amount-kingdoms.png)

*Kingdoms, a few seconds after `+atm` with about 2600 mana in store: 4.0BB fills it, the hack adds 1000.*

## Configuration example

```yaml
hacks:
  console.atm-amount: true           # about 4.3 x 10^12: fills storage
```

```yaml
hacks:
  console.atm-amount: 5000           # +ATM gives 5000 metal and 5000 energy
```

## Details

### Behaviour

`+ATM` adds `amount` to both the metal and the energy of the player being viewed. The amount is held as a single-precision number, and each sum is single precision too, so a value that single precision cannot hold exactly is rounded (for example 1 plus a very small fraction becomes 1).

The default, 4294967296000, is far above any storage. The economy then clamps both resources to the player's storage, so `+ATM` leaves both full.

With the hack off, the amount is 1000 whatever the parameter says.

`+ATM` stays a cheat: it runs only when cheats are allowed.

### 3.1c baseline

`+ATM` adds 1000 metal and 1000 energy.

### Network games

`+ATM` is a cheat line that is sent to every player and run on every machine, each with its own console. Every machine must use the same amount; the hack is part of the profile hash.

### Interactions

None.

### Implementation notes

- Applied in `console_apply_rules` in `src/totala/ui/console/src/commands.cpp` (module `src/totala/ui/console`), which reads `MatchRules::console.atm_amount` and stores it in `Console::atm_amount`; the command itself is `add_atm_resources` in the same file.
- Tested by `test_mod_console_rules` in `src/totala/ui/console/tests/console_test.cpp` (ctest `ui-console`): the default amount, the single-precision rounding, a small amount, and 1000 with the hack off. The application's console checks hold under any profile: `src/totala/app/runtime_console_cheats.cpp` reads the amount from the console, and the network game's check in `src/totala/app/netgame/runtime_session_cheats.cpp` takes each machine's amount from its own profile's rules through `console_atm_amount` in `src/totala/ui/console/src/commands.cpp`, from which `console_apply_rules` also sets `Console::atm_amount`.

### Kingdoms

4.0BB's `+ATM` fills the mana store to its cap, so the baseline is an amount no store holds. With the
hack on it adds `amount` mana, never past the cap.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `console.atm-amount`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `console.atm-amount: true` | On, every parameter at its default. |
| `console.atm-amount: {amount: 4294967296000}` | On, the parameters named set and the rest at their defaults. |
| `console.atm-amount: {preset: baseline}` | On, starting from a preset; parameters named beside `preset` replace its values. |
| `console.atm-amount: 4294967296000` | On, the shorthand: a bare value sets `amount`. |
| `console.atm-amount: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `amount` | `decimal` | metal and energy | `0` to `1000000000000000.0` | - | `1000` | `4294967296000` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

| Preset | Values |
| --- | --- |
| `baseline` | `{amount: 1000}` |

`baseline` sets every parameter to its 3.1c value: the hack is on and plays as 3.1c.

### Shorthand

The hack has one parameter, so a bare value sets `amount`: `console.atm-amount: 4294967296000` is `console.atm-amount: {amount: 4294967296000}`.

### In Kingdoms

A profile whose base is `tak-30bb` has these parameters instead:

| Parameter | Type | Unit | Allowed | Length | Baseline (4.0BB) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `amount` | `decimal` | mana | `0` to `1000000000000000.0` | - | `1000000000000000.0` | `1000` | `fixed` | `sim` | - |

| Preset | Values |
| --- | --- |
| `baseline` | `{amount: 1000000000000000.0}` |

A bare value sets `amount`.

### Every parameter at its default

```yaml
hacks:
  console.atm-amount:
    amount: 4294967296000
```
<!-- END GENERATED: schema -->
