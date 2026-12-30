# Key table

`--check-key-table FILE` starts a headless skirmish, plays every row of `FILE` through `Runtime::dispatch_event`, and compares the effect of each row with the file. The check writes `key-table-observed.tsv` in the working directory, including when a row does not match. It writes any saved toggle back before it exits, so the preferences file is the same after a run as before it.

`base.tsv` is today's game, with no mod: 232 rows. `hacks.tsv` plays those rows again with the twelve catalogue hacks turned on, then the rows that exist only while those hacks answer: 272 rows. Where a hack's action replaces the base action, the hacks row is named by the replacing action. A migration ticket that changes a row updates the table in that ticket and says why in its report. `new-actions.tsv` plays the actions a layout may bind, with `new-actions/oakeys.yaml`, and with the megamap hack on. That layout also gives the speed keys Alt and Primary with the wheel: those turns change the speed, and neither zooms nor opens the megamap, while with Mouse wheel zoom off Alt and the wheel down still opens the megamap. The megamap's toggle takes Ctrl with the wheel up there too, which opens and closes it with Mouse wheel zoom on. It leaves Zoom in unbound and moves Zoom out to Alt with the wheel down, so the zoom follows its own chords: the wheel up zooms in on no turn, and the wheel down zooms out with Alt held and not alone or with Shift. The other tables keep the stock zoom, and their plain wheel zooms each way. `tags.tsv` is `base.tsv` plus the Category-word rows, played with `tags/oakeys.yaml`: J selects KBOT on screen, J twice with one construction kbot off screen selects it too, Shift+J keeps the aircraft, Q selects the units on screen that are not aircraft, and Y names a tag the loaded units lack.

## Columns

The header is `row`, `setup`, `input`, `effect`, separated by tabs.

`row` is a catalogue action id plus a variant after `:`. Variants of one action share its stem. The id is unique in the file.

`setup` is `;`-joined words applied after the match is put back to one start, and before the effect is read:

- `select=none|commander|builder|factory|aircraft|combat|all`
- `interface=left-click|right-click` (every `pointer.` row names one)
- `switch-alt=on`
- `wheel-zoom=off`
- `megamap=open` (the megamap open before the input)
- `armed=build|attack`
- `chat=open`
- `menu=open`
- `unit-info=open`
- `shared`
- `watcher`
- `developer`
- `debug-keys`
- `marker=received`
- `platform=macos` (played only on macOS; skipped elsewhere, and not counted)
- `escape-menu` (Escape opens the game menu)
- `double-click=map` (Double-click selects On the map; without it, On screen)
- `seat=watcher` (the local player's seat only watches; a `watch.lock-view` row starts with the first row's view on show)
- `queued=one` (one unit on the selected factory's queue)
- `full-3d=on` (the Full 3D view's camera answers its drags)
- `photo=open`
- `far=commander|builder|factory|aircraft|combat` (one more unit of that role, spawned out of the view, and removed after the row)

`input` is one of:

- `key <scancode> [ctrl] [alt] [shift] [primary] [repeat] [twice] [held=<scancode>] [types=<character>]`
- `hold <scancode> <milliseconds>`
- `button <left|right|middle|back|forward|six|seven> <place> [clicks=2] [ctrl] [alt] [shift] [primary] [held=<scancode>]`
- `drag <left|right|middle|back|forward|six|seven> <battlefield|queued-site> [held=<scancode>] [modifiers]`
- `wheel <up|down> <battlefield|megamap> [modifiers]`

`primary` is Command on macOS and Ctrl elsewhere. `twice` on a key plays that chord again with nothing between the two presses. `types=` on a key is a grammar extension: the key's events carry that one character, as another keyboard layout's key in that place does, in place of the US keyboard's. `held=` on a key or a button is a grammar extension: the named key is down for the gesture (a build tool, or the whiteboard key). Places are `battlefield`, `unit`, `minimap`, `build-button`, `queued-site`, `resource-row`, and `edge-left`, `edge-right`, `edge-top`, `edge-bottom`. The edge rows still say `button` so they stay in the grammar; the check moves the pointer to that outermost window pixel and does not press, because a click there would land on a gadget. Those rows are `camera.edge-scroll`. `pointer.pan` is the middle button.

`effect` is `;`-joined `name=value` of the probes that changed, sorted by name, or `none`. Probes are counts, roles, and on/off words. They are never a function name, a unit name, a status line, or a map coordinate.

## How to regenerate

From a build with the self-checks, in an empty working directory:

```
open-annihilation --game-dir "$OA_GAME_DIR" --skip-intro --mute \
  --check-key-table src/totala/app/key-table/base.tsv \
  --preferences-file /tmp/K03-key.conf
```

Copy `key-table-observed.tsv` over `base.tsv` only after reading every row against the code. Repeat with `--mod` pointing at a profile that turns on `ui.megamap`, `ui.whiteboard`, `ui.resource-panel`, `ui.selection-shortcuts`, `ui.build-tools`, `ui.click-snap`, `ui.build-preview`, `ui.options-dialog`, `ui.display-modes`, `console.key-remaps`, `teams.alliance-menu-all-game-types`, and `units.build-rotation`, and copy that observed file over `hacks.tsv`.

The check puts the match back to one start before every row, so a row's effect does not depend on the row before it. `chat.send` types the letter `a` and then the input key; the letter is not a column. Squad 1, and every other select or add digit except `group.select-2`, is assigned to the commander and the selection is cleared again before the row, so those rows recall a squad that exists. `group.select-2` is the empty squad and clears the selection. A row whose place is `megamap` opens the megamap as setup, with Mouse wheel zoom as the row's setup leaves it. `armed=attack` presses A, and `armed=build` presses a build button, before the effect is read. `build.move-queued-site` shift-clicks a build onto the queued site before the drag. `whiteboard.wipe` starts with one line on the battlefield, so the right drag has a mark to remove. `whiteboard.move` and `whiteboard.erase` start with one marker. `O` is `panel.orders-tab` and `G` is `order.guard`: those stems name the panel and the guard order the keys give today. A build click records `site=free` when the ground under it is not a metal spot. Home with no selection selects the commander; the start view is already on the commander, so that row may name no `camera` probe. The `:far` and `:on-map` double-click rows (`pointer.select-type`, and `pointer.select-type-on-screen` in `hacks.tsv`) have a third Peewee off screen: the double-click selects the two on screen, and with `double-click=map` all three, with or without the selection-shortcuts hack.

The `:azerty` and `:qwertz` rows of the speed keys play other layouts' keys with `types=`. On a French Mac keyboard the key a US keyboard has as `/` types `=` and speeds up, the one it has as `=` types `-` and slows down, and the one it has as `-` types `)` and does nothing (`game.speed-down:azerty-paren`). On a German keyboard the key a US keyboard has as `]` types `+` and speeds up. The speed keys follow what a key types, so none of these rows depends on where the key sits.

On the minimap, `pointer.minimap-jump` and `pointer.minimap-scroll` are both the button that gives no orders, the left one in the right-click interface and the right one in the left-click interface, so their rows press the same button and the view jumps. The other button keeps its battlefield role there: the `pointer.command:minimap` rows give the selected combat unit its move to the minimap's point, and the view stays. `swapped-buttons/oakeys.yaml` puts both on the right button, the one its exchanged roles give no orders with in the right-click interface; a layout holds one set of chords for both interfaces, so in the left-click interface its right button moves the view from the minimap too, and its left button, the command button there, gives the order on the minimap. `minimap-buttons.tsv` plays the minimap with `minimap-buttons/oakeys.yaml`, as a player who moved its buttons: Minimap jump on the middle and the right buttons moves the view and gives the selection no order in either interface, and with Minimap scroll unbound the left button moves the view in neither, while in the left-click interface it still gives the order.

`moved-mouse/moved-mouse.tsv`, with no mod, and `moved-mouse/hacks.tsv`, with the twelve hacks, play every mouse and wheel command away from its default button with `moved-mouse/oakeys.yaml`. An `:old` row plays the button the default gives the command, which does nothing there. `app-action-use` reads these tables, `swapped-buttons.tsv` and `minimap-buttons.tsv`: a mouse command the key editor offers passes it only when a row on a moved button had an effect and its `:old` row had none, so a new mouse command needs both rows. A row on the button its layout gives Select or Command proves nothing for another command, which may only follow that button. Mouse look answers in the left-click interface alone, and the editor offers it only there. In the left-click interface Select and Command share a button by default, and the right button drops the selection, as in 3.1c. With Command on a button of its own, that button gives the pointer's order and the select button only selects, or forces an attack with the force modifier held (`pointer.select:force`). Rotate wheel has no row, as no building of the game's own turns.

Digits 2 to 9 are one row each, set up as digit 1 is: `group.assign-<n>`, `group.select-<n>`, `group.add-<n>` and `build.page-<n>`. Selecting the commander already shows build page 2, so `build.page-2` records `none`. Pages 3, 4 and 5 move the page. Pages 6 to 9 do not move a page the commander does not have, so those rows are `none`.

## Rows left out

`ui.keys-overlay` is Primary+`/` in the default, so `base.tsv` and `hacks.tsv` each play it, and Ctrl+`/`, while a building is being placed. Both are `none`: the chord does not turn the building, and the overlay draws nothing. The other new actions stay unbound in the default and are played from `new-actions.tsv`: `build.cell-1` to `build.cell-12` on the number row's places, `camera.zoom-in-key` on `[`, `camera.zoom-out-key` on `]`, `camera.zoom-reset` on `\`, `chat.open-allies`, `ui.release-pointer`, `megamap.jump` on a double-click, `order.cancel` and `select.clear`. `select.category-*` is in the tables for a letter the loaded units tag and no named Ctrl action holds (`select.category-w` for `CTRL_W`). `camera.bookmark-*` and `game.health-bars-mode-*` are in the tables too. A bookmark return stores the view, moves it, then recalls, so its effect is the return. The main menu's quick keys, and touch and pad input, have their own checks.

`ui.quit` is the system's own quit and ends the process, so the table does not play it.

`order.force-modifier`, `order.queue-modifier` and `select.add-modifier` have no effect alone. They are recorded as the `:ctrl` and `:shift` variants of the rows they change: `order.attack:ctrl` for the force modifier, `order.attack:shift` and `order.move:shift` for the queue modifier, and `select.builders:shift` for the add modifier (`select.idle-builders:shift` in `hacks.tsv`).

`game.resource-panel` hides the panel only when it has rows. This skirmish has none, so F4 stays `game.kill-board`.

`watch.player-view` and `watch.lock-view` are a double-click on a resource-panel row, and that click is answered only while the local player is a watcher. This skirmish's commander is not one, so `base.tsv` and `hacks.tsv` leave them out. The `watcher` word sets extension state for the speed keys alone; `moved-mouse/hacks.tsv` seats the player as a watcher with `seat=watcher` and plays both: `view=row-1` when the row's view is taken, and `view-lock=on` when its camera is followed.

`camera.classic-view`, `camera.unlocked`, `pointer.camera-orbit` and `pointer.camera-pan` are catalogue actions and are in both tables. Their effect is `none`: the Full 3D view is not on in those rows. With `full-3d=on` an orbit is `turn=moved`, read before the frame that draws it, and a pan is a `camera` probe. `build.move-queued-site` is `queued-site=moved` and `whiteboard.move` is `whiteboard=moved`; the new place is not told, as it is a coordinate. `whiteboard.draw` is the held backslash and is `none`. `whiteboard.erase` records `whiteboard=wiped`.

Chat's Up and Down are not catalogue actions. They are `chat.open:up` and `chat.open:down`, and the line stays open. B and Y box-select by the same filters as W. The catalogue names `select.box-combat`, `select.box-builders` and `select.box-factories`; those three rows are in `hacks.tsv`, where the filters answer.

A refilled store, the debug overlay, the debug info line, a pinned unit, build spacing, the status strip, and repeating an empty console line are not probes. Those rows are `none` when nothing else changed. The zoom is one: `zoom=in` or `zoom=out` when the zoom the view eases to moved. A wheel on the battlefield does not move the view's x or z on its own, so its effect is that zoom, the megamap opening or closing, or `none`. Home and N say `camera=centred` when the view jumps on both axes. A full-screen switch or the settings column can clamp the same view into a narrower battlefield; that clamp follows the display, so it is not a `camera` probe. A box drag that covers no unit, a building that can face only one way, and build spacing leave those rows at `none`. With the twelve hacks on, Ctrl+B, Ctrl+F and Ctrl+S take the hack's action, and Tab and Shift+Tab open the megamap, with Mouse wheel zoom on or off, so those rows record the new effect.
