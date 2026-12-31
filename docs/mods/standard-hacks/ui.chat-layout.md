# Chat Layout

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.chat-layout` |
| Games | Total Annihilation and Kingdoms |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 7 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

The message log can start at the middle of the battlefield, at its top or near its foot, in place of the top left. The game's own messages can stay at the top left while the players' chat moves.

![The same three chat lines: at the top left when off, at the bottom centre with the newest last when on](images/ui.chat-layout.png)

![Kingdoms: the same chat line typed in both games. The original shows it at the top left; Open Annihilation shows it at the bottom centre of the battlefield.](images/ui.chat-layout-kingdoms.gif)

*Kingdoms: the same line in Kingdoms 4.0BB (left) and in Open Annihilation with the hack on (right).*

## Configuration example

```yaml
hacks:
  # Chat near the foot of the screen, newest line last, growing upwards;
  # the game's messages stay at the top left.
  ui.chat-layout: {anchor: bottom-center, rows: 6, grow-up: true, split: true}
```

## Details

### Behaviour

- **`anchor`** is where the log starts:
  - `top-left`: where 3.1c puts it.
  - `top-center`: on the same row, its left edge at the middle of the battlefield.
  - `bottom-center`: its left edge at the middle, and `rows` rows above the battlefield's foot.
- **`offset-x` and `offset-y`** move it from there, in pixels at 100% interface size. The first row always stays on the battlefield.
- **`rows`** is the most rows shown at once. When there are more, the oldest lines give way. The player's own setting for the number of message lines still applies.
- **`grow-up`** keeps the newest line in one place, with older ones above it. With `bottom-center` that place is the battlefield's last row.
- **`split`** moves only the players' chat. The game's messages stay at the top left, at most `game-rows` of them. Chat is every line that starts with `<`, as a typed line does, and a player's ping.

The log keeps clear of the clock and of the touch controls, as it does at the top left. Which messages show is still the player's own choice.

In Kingdoms the same settings place the message list in the battlefield, between the side panel and the bottom bar. The players' chat is every line a player typed.

### 3.1c behaviour

Every line shows at the top left of the battlefield, the oldest first, running down.

### Kingdoms behaviour

The same as in 3.1c: every line at the top left of the battlefield, running down.

### Network games

This changes only what this machine shows. Players of one game may differ in it.

### Implementation notes

- `message_log_places` in `src/ui/message-log/src/message_log.cpp` works out where the parts go, for both games.
- `Runtime::message_log_places` in `src/totala/app/runtime_messages.cpp` gives it the battlefield, and `draw_message_log` in `src/totala/ui/hud/src/chat_panel.cpp` picks and lays out their lines.
- In Kingdoms `ui_hud_draw_messages` in `src/kingdoms/ui/hud/src/messages.cpp` draws each part.
- Tests: `ui-message-log`, `ui-hud-chat-panel` (`test_message_log_parts`) and `kingdoms-ui-hud-messages`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.chat-layout`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.chat-layout: true` | On, every parameter at its default. |
| `ui.chat-layout: {anchor: bottom-center}` | On, the parameters named set and the rest at their defaults. |
| `ui.chat-layout: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `anchor` | `enum` | - | `top-left`, `top-center`, `bottom-center` | - | `top-left` | `bottom-center` | `fixed` | `view` | - |
| `offset-x` | `int` | pixels | `-4096` to `4096` | - | `0` | `0` | `fixed` | `view` | - |
| `offset-y` | `int` | pixels | `-4096` to `4096` | - | `0` | `0` | `fixed` | `view` | - |
| `rows` | `int` | rows | `1` to `30` | - | `30` | `8` | `fixed` | `view` | - |
| `grow-up` | `bool` | - | `true`, `false` | - | `false` | `false` | `fixed` | `view` | - |
| `split` | `bool` | - | `true`, `false` | - | `false` | `false` | `fixed` | `view` | - |
| `game-rows` | `int` | rows | `1` to `30` | - | `30` | `30` | `fixed` | `view` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

This hack has no presets.

### Shorthand

This hack takes no shorthand: write `true`, `false` or a parameter map.

### Every parameter at its default

```yaml
hacks:
  ui.chat-layout:
    anchor: bottom-center
    offset-x: 0
    offset-y: 0
    rows: 8
    grow-up: false
    split: false
    game-rows: 30
```
<!-- END GENERATED: schema -->
