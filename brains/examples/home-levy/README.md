<!--
SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
SPDX-License-Identifier: GPL-3.0-only
-->

# Home Levy

The monarch stays home. From its own build menu the script picks a land
yard and that yard's cheapest land fighter, and on a tie the one with the
longer range. It also picks a land income building, the one whose
metalmake is highest. The monarch builds two yards, then that income
building. Finished yards keep replacing the fighter as soldiers die. A
fighter walks toward a seen monarch, or toward the nearest other enemy
this seat can see, and fires on that ground from its own weapon range.
With nothing in sight, fighters spread out around the point opposite
their monarch. Every 600 ticks they switch between a close search and
a wider sweep.
Nothing in the script is a stored start or a side's unit name, so the
package plays whichever side the seat is given. The level is Levy.

Home Levy wins from either seat against an idle opponent on Alkhest
Quadrille, seed 2. It does not beat the built-in player in these matches.

## Against an idle opponent

From the repository root, set `OA_KINGDOMS_GAME_DIR` to the installation
folder and run the native check. Use the path to the game executable
built on your system for `--native`.

```sh
OA_KINGDOMS_GAME_DIR="/path/to/Kingdoms" \
  python3 tools/check_native_kingdoms_example_brain.py \
  --native "$PWD/build/open-annihilation" \
  --brain "$PWD/brains/examples/home-levy" --game kingdoms
```

The check creates a temporary brain that gives no orders. Home Levy
plays side 0 and the idle brain plays side 1. The check swaps their
seats and runs each pairing twice in fresh folders. Both runs must
finish within 54,000 ticks with the same result and digest.

Home Levy on seat 1, sides `0,1`

```text
brain match: end tick 14368 winner seat 1 reason last-standing
brain match: digest 5c4164d2b618f09c
```

Home Levy on seat 2, sides `1,0`

```text
brain match: end tick 11204 winner seat 2 reason last-standing
brain match: digest 45e05c747a109486
```

## Against the built-in player

The check also plays these two matches on the same map and seed.
With Home Levy on seat 1, side 0, both monarchs survive to the tick
limit. The built-in player wins when Home Levy plays seat 2, side 2.

```sh
open-annihilation --game kingdoms --game-dir "$OA_KINGDOMS_GAME_DIR" \
  --skip-intro --mute --headless-check \
  --brain-match brains/examples/home-levy,builtin \
  --brain-sides 0,1 \
  --brain-map "Alkhest Quadrille" --seed 2 --match-ticks 54000
```

```text
brain match: end tick 54000 winner none reason time
brain match: digest e52717bc27f96c34
```

```sh
open-annihilation --game kingdoms --game-dir "$OA_KINGDOMS_GAME_DIR" \
  --skip-intro --mute --headless-check \
  --brain-match builtin,brains/examples/home-levy \
  --brain-sides 1,2 \
  --brain-map "Alkhest Quadrille" --seed 2 --match-ticks 54000
```

```text
brain match: end tick 34188 winner seat 1 reason last-standing
brain match: digest f2bfa5e28f30554e
```

The registered check is `native-kingdoms-example-brain`.
