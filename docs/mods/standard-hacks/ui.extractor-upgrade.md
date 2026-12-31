# Metal Extractor Upgrade

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.extractor-upgrade` |
| Games | Total Annihilation |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A better metal extractor can be placed right over an old one. The builder reclaims the old one first, then builds the new one in its place.

![A better extractor over an old one: off, the site is refused; on, the builder reclaims the old one and builds the new](images/ui.extractor-upgrade.gif)

## Configuration example

```yaml
hacks:
  ui.extractor-upgrade: true
```

## Details

### Behaviour

With a metal extractor armed, a site that is refused only because the player's own finished extractor stands there is allowed, if the armed one extracts more metal. The click gives each selected builder two orders: reclaim the old extractor, and build the new one at the site.

- A builder that cannot reclaim gets neither order.
- With Shift held, both join the builder's queue.
- Between the two there is no extractor on the spot.

### 3.1c behaviour

The site is refused until the old extractor is gone.

### Network games

The builders get ordinary orders, so other machines need nothing. Players of one game may differ in this setting.

### Implementation notes

- `Runtime::lesser_extractor_at` in `src/totala/app/runtime_world_draw.cpp` finds the old extractor and `Runtime::issue_pending_build` gives the orders.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.extractor-upgrade`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.extractor-upgrade: true` | On. |
| `ui.extractor-upgrade: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  ui.extractor-upgrade: true
```
<!-- END GENERATED: schema -->
