# Even Automatic Sharing

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `sharing.even-auto-share` |
| Games | Total Annihilation |
| Area | Sharing (`sharing`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

When a player shares surplus metal or energy automatically, every ally who needs it gets an even part. In 3.1c
one ally gets it all.

![Diagram: 200 metal is shared; off, one of three allies gets all of it; on, each gets a part](images/sharing.even-auto-share.png)

## Configuration example

```yaml
hacks:
  sharing.even-auto-share: true
```

## Details

### Behaviour

As in 3.1c, every 60 ticks a player who shares a resource gives away a third of the metal, or half of the
energy, above their `+setsharemetal` or `+setshareenergy` threshold. With the hack on:

- it goes to each ally played on another machine whose store is a smaller part of their storage than the
  sharing player's, and who has room for at least 1;
- the amount is divided evenly. An ally without room for an even part gets what fits, and the rest is divided
  among the others;
- when an even part would be under 1, the fullest ally is left out and the amount divided again;
- the sharing player always keeps a little of the resource.

Shared sight is not changed.

### Network games

The sharing player's machine does the sums and sends each gift as an ordinary one, which any machine takes.

### Implementation notes

- `share_evenly` and `divide_evenly` in `src/totala/netgame/match/src/net_match.cpp`.
- Tests: `net-match` (`automatic_sharing_divides_evenly`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `sharing.even-auto-share`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `sharing.even-auto-share: true` | On. |
| `sharing.even-auto-share: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  sharing.even-auto-share: true
```
<!-- END GENERATED: schema -->
