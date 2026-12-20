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
With nothing in sight it walks toward the point opposite this monarch.
Nothing in the script is a stored start or a side's unit name, so the
package plays whichever side the seat is given. The level is Levy.

This is a starting point for those calls. On the matches below it does
not beat the built-in player.

Seat the folder `brains/examples/home-levy`. Two headless matches against
the built-in player, on Alkhest Quadrille, seed 1. The first puts the
example on seat 1, side 0. The built-in player is last standing. The
second puts the example on seat 2, side 2. The built-in player is last
standing there too.

```sh
open-annihilation --game kingdoms --game-dir "$OA_KINGDOMS_GAME_DIR" \
  --skip-intro --mute --headless-check \
  --brain-match brains/examples/home-levy,builtin \
  --brain-sides 0,1 \
  --brain-map "Alkhest Quadrille" --seed 1 --match-ticks 54000
```

```text
brain match: end tick 53156 winner seat 2 reason last-standing
brain match: digest 702c8f8b58b74beb
```

```sh
open-annihilation --game kingdoms --game-dir "$OA_KINGDOMS_GAME_DIR" \
  --skip-intro --mute --headless-check \
  --brain-match builtin,brains/examples/home-levy \
  --brain-sides 1,2 \
  --brain-map "Alkhest Quadrille" --seed 1 --match-ticks 54000
```

```text
brain match: end tick 53112 winner seat 1 reason last-standing
brain match: digest 628b2b4058dc2d74
```

Each of those digests repeated on a second run. The same lines are the
check `native-kingdoms-example-brain`.
