# Factory Repeat

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `orders.factory-repeat` |
| Games | Total Annihilation and Kingdoms |
| Area | Orders (`orders`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A factory can repeat the units it builds, and it can pause production so the unit it has started stays as it is. Both are off until the player turns them on. 3.1c builds the queue once and does not hold a factory.

The page of a selected factory shows Repeat and Pause side by side in the Cloak button's place, on the Orders page and on a mod's page that holds orders and buildings together. A lamp on each is lit when it is on, and dimmed when only some of the selected factories have it on. A click turns the control on for every selected factory of the player, or off when all of them had it on. A selected unit that can cloak keeps its Cloak button, and the pair is not shown.

![A kbot lab with two units queued. Off, it stops after them. On, Repeat keeps the queue going, and Pause holds the unit it has started](images/orders.factory-repeat.gif)

![Repeat and Pause on the ARM and CORE panels: off, repeating, repeating and paused, and two factories of which one repeats](images/orders.factory-repeat.png)

A mod can bring its own buttons. A page with gadgets whose names end in `REPEAT` and `PAUSE` keeps their places, and hides Cloak only when they cover it. Their pictures come from the page's own GAF or from the side's `anims/ARMGEN.GAF` or `anims/CORGEN.GAF`, under names such as `ARMREPEAT`: off, on and mixed, each followed by the same held down. Art with fewer pictures has one a state. Without art, the buttons are made from the side's Cloak button: its blank face, its lamp and the game's lettering.

![Kingdoms, a barracks asked for one swordsman. In 4.0BB it trains one and stops. In Open Annihilation, with Repeat lit, it trains one after another.](images/orders.factory-repeat-kingdoms.gif)

*In Kingdoms, a barracks asked for one swordsman. Left: 4.0BB trains one and stops. Right: with Repeat lit, it goes on training them.*

## Configuration example

```yaml
hacks:
  orders.factory-repeat: true
```

## Details

### Behaviour

Repeat. When a repeating factory finishes a unit, one more of that unit goes to the back of its build queue, ahead of the move and patrol orders the factory gives its units. The last build entry takes the extra when it is the same unit. Otherwise a new entry of one is inserted after the last build entry. A queue of one entry keeps its count: the extra is added before the completion takes one away. Order, amounts, later edits and rally orders stay. A unit the player queues later goes ahead of the repeated one when its entry was newly inserted. Turning Repeat off lets the queue run out.

Pause. The factory starts no new unit and does no work on the one it is building. The unfinished unit neither decays nor is refunded. Builders who help still finish it, and it then leaves as usual. A paused factory with an empty queue stays open until Pause is off. Turning Pause off goes on with the same unit at once.

A dead factory, one that is captured or given away, and a new battle all start with both off. A computer player never has either flag set. A watcher and a replay's viewer cannot press the buttons.

### Kingdoms behaviour

Every building that makes units has the pair, such as a barracks or a keep. REPEAT and PAUSE are two small boxes above the first picture of its build menu; the word is bright while the control is on, and half bright when only some of the selected buildings have it on. Repeat and Pause work as above, with one difference: a paused building whose queue is empty closes, as any idle one does. It holds production all the same, and starts nothing until Pause is off. A saved battle keeps both.

### 3.1c behaviour

A factory builds each queued unit once and then stops. Nothing holds production, and an empty queue closes the factory. The same holds in Kingdoms 4.0BB.

### Network games

All machines must use the same setting; it is part of the profile hash. The two flags belong to the factory's owner. No new packet carries them: the owner simulates the factory, and the units it produces travel as they already do. A watcher or another player who selects the factory sees the buttons off, because the flags are not in the shared unit record. An old recording plays as before, because a recording gains nothing from this hack.

### Implementation notes

- The flags are one byte a unit slot in the match's `factory-repeat` save table, written only while the hack is on and left out of the shared digest. Repeat is bit 1, pause is bit 2, and the paused factory left open is bit 4.
- `repeat_finished_build` runs when a build completes, before the queue count falls. `set_factory_paused` holds the build and wakes it again when pause ends.
- The Orders page calls `present_factory_controls` and `press_factory_control`. The actions `order.factory-repeat` and `order.factory-pause` are unbound.
- `factory_button_art` makes the buttons' pictures from the Cloak button, and `factory_button_sequence` picks a mod's own before them.
- Both games keep the flags with `FactoryControls` (`src/sim/factory-controls`). Kingdoms: the factory order in `src/kingdoms/sim/orders/src/construction_orders.cpp` asks them, and `src/kingdoms/app/src/runtime_factory_controls.cpp` draws and presses the pair.
- Tests: `sim-factory-controls`, `kingdoms-app-order-hacks`, `match-missions-orders` (`factory_repeat_and_pause`), `ui-hud-order-panel`, `app-factory-button-art`, `app-gui-actions`, and `netgame-match-runtime`. `tools/check_native_hacks.py orders.factory-repeat` plays it in the running game.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `orders.factory-repeat`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `orders.factory-repeat: true` | On. |
| `orders.factory-repeat: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  orders.factory-repeat: true
```
<!-- END GENERATED: schema -->

## Keys

<!-- BEGIN GENERATED: keys -->
| Action | Default chords | What it does |
| --- | --- | --- |
| `order.factory-repeat` | `—` | Repeats the units a factory builds |
| `order.factory-pause` | `—` | Holds a factory's production |
<!-- END GENERATED: keys -->

Neither action has a default key. Both can be bound in the [key editor](../../keys.md#the-key-editor), under Orders, while this hack is on.
