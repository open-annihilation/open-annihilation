# Grid Build

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.grid-build` |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A whole grid of buildings can be laid in one drag, by holding Alt with the build tools' line key.

![The build tools' line key and a drag: off, a line of buildings; on, with Alt held, a grid](images/ui.grid-build.gif)

![The grid in the Full 3D view with the camera turned](images/ui.grid-build-full-3d.png)

![The same grid in 3.1c with a mod that has it](images/ui.grid-build-compare.png)

## Configuration example

```yaml
hacks:
  ui.build-tools: true
  ui.grid-build: true
```

## Details

### Behaviour

With a building armed, hold the line key (`build.line`) and click where the grid starts, as for a line. While Alt (`build.snap-override`) is held too, the sites under the cursor are a grid from there to the cursor instead of a line. The next click gives the whole grid and ends the tool.

- Along each axis there is one building at the start, and one more for each whole footprint plus the tool's spacing the cursor is away.
- The first row runs from the start toward the cursor's side, the next one back, and so on, so that a builder does not walk back along each row.
- A grid of more than 999 buildings shows no sites, and the click says so.

[ui.build-tools](ui.build-tools.md) has to be on, since the grid is one of its line tool's shapes.

### 3.1c behaviour

3.1c places one building with each click.

### Network games

This changes only what this machine shows. Players of one game may differ in it.

### Implementation notes

- `grid_build_slots` in `src/totala/app/view_rules.cpp`, laid by `Runtime::lay_build_tool`. Each site is given as a queued build click.
- Test: `app-view-rules` (`build_tool_layouts`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.grid-build`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.grid-build: true` | On. |
| `ui.grid-build: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  ui.grid-build: true
```
<!-- END GENERATED: schema -->

## Keys

<!-- BEGIN GENERATED: keys -->
| Action | Default chords | What it does |
| --- | --- | --- |
| `build.line` | `@KeyX` | Held while placing: drag lays a line, a click rings a unit |
| `build.snap-override` | `Alt` | Held: no mex or wreck snap, and drag queued orders |
<!-- END GENERATED: keys -->
