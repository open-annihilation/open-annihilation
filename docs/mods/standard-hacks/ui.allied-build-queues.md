# Allied Build Queues

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.allied-build-queues` |
| Games | Total Annihilation |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

While Shift is held, the buildings allies have queued are outlined on the battlefield in two tones of purple, beside the player's own in green and blue. 3.1c outlines only the player's own.

![An ally's commander at the metal extractor it builds: without the hack on the left, outlined in purple with it on the right](images/ui.allied-build-queues.png)

![The same moment in both games with Shift held: Total Annihilation 3.1c on the left outlines the player's own two queued buildings in blue and nothing of the ally's; Open Annihilation on the right also outlines the ally's five queued buildings in purple.](images/ui.allied-build-queues-comparison.png)

*One saved game, Shift held in both: 3.1c shows only the player's own queue, and with the hack the ally's queued buildings show in purple.*

## Configuration example

```yaml
hacks:
  ui.allied-build-queues: true
```

## Details

### Behaviour

Holding the order-queue modifier (Shift, unless the player moved it) shows the order overlays, as in 3.1c. While the unit under the cursor, the unit the camera follows or the unit in the info panel is a builder, the queued buildings of every ally are outlined too, a light purple line around a dark one.

- An ally is a player in the game with whom the alliance goes both ways.
- The player's own outlines lie over the allies' where two share a place. While the cursor is over an ally's builder, the allies' lie on top.
- Only buildings are outlined, not the units a factory has queued, nor any other order of an ally.
- A replay outlines none.

The [megamap](ui.megamap.md) outlines allies' queued buildings in dark purple with or without this hack; those told by another machine only with it.

### 3.1c behaviour

Only the player's own queued buildings are outlined.

### Network games

This changes only what this machine shows; the simulation does not know of it.

The queues of computer players this machine runs are read from their orders. An ally on another machine tells its own, when both machines have this hack and [network.chat-extension-channel](network.chat-extension-channel.md) with `framing: sub-id-dispatch`; without either it shows none. The queues travel only while someone looks at them:

- While Shift is held, this machine asks each ally on another machine for its queued buildings, and asks again every 2 seconds.
- The ally's machine looks at its player's orders ten times a second and sends what changed since the last list it was told arrived, or the whole list. A part without an answer goes again after a second.
- It stops 6 seconds after it was last asked. A list whose owner has been silent for 10 seconds is dropped, unless the game is paused, and an ended alliance drops it at once.
- A list holds at most 1,200 buildings. One machine sends at most 200 of these messages a second.
- A watching player is told nothing and tells nothing, nor does a machine tell the queues of its computer players.

### Implementation notes

- `draw_selection_overlays` in `src/totala/ui/hud/src/order_overlays.cpp`, with `OverlayContext::allied_sites` set by `Runtime::draw_order_overlays`.
- `AlliedQueues` in `src/totala/netgame/wire/allied_queues.cpp` keeps what the machines tell each other. The message is a 65-byte chat record whose text starts with a zero byte, which 3.1c shows as nothing; `oa/netgame/allied_queues.hpp` gives its layout. `NetworkPlay::share_queued_sites` drives it once a frame.
- Tests: `ui-hud-order-overlays` (`test_selection_and_stockpile`), `net-allied-queues`, and `native-net-loopback-allied-queues`, in which one machine is told a building the other's commander has queued.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.allied-build-queues`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.allied-build-queues: true` | On. |
| `ui.allied-build-queues: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  ui.allied-build-queues: true
```
<!-- END GENERATED: schema -->
