# The battle camera and a game's camera adapter

One controller, `oa::app::BattleCamera`, moves the battlefield view of every
game the engine plays. Each game gives it one `oa::app::CameraAdapter`: the few
facts only that game knows. The interface is
`src/app/shell/include/oa/app/shell/battle_camera.hpp`, what the controller
remembers is `battle_camera_state.hpp` beside it, and the controller is
`src/app/shell/src/battle_camera.cpp`, with the buttons' roles in
`battle_camera_roles.cpp`.

Total Annihilation is the controller's first client: `Runtime::camera_`, whose
adapter `src/totala/app/ta_camera_adapter.cpp` fills. Its other code still reads some
of the camera's fields by their own names in `Runtime`, which refer to the
controller's `State`. Kingdoms is its second: every camera input of a battle and
its turned view go through the controller
(`src/kingdoms/app/src/runtime_camera.cpp`). What its adapter supplies is set
out below.

## What the controller does

The controller holds the view and answers every camera input of a battle, in
every renderer (Software, Hardware 2D and Full 3D):

- **Place.** The view's exact place in map pixels, the whole map pixel the
  frame draws from, its offset between map pixels, and the centre a wider view
  left past the map's edge (the held view), within the view's limits for the
  zoom and the *View past map edge* setting. Nothing else moves the drawn view.
- **Scroll.** The pan actions held (`camera.pan-*`) and the screen's outermost
  pixels (*Edge scroll*): one steady distance a frame at the game's scroll
  speed, at any frame rate. A scroll ends a follow.
- **Middle pan.** A middle-button click or drag pans on its own curve from the
  anchor (*Middle-click pans*), and stops on any other button, the wheel, a
  key, or a loss of focus.
- **Centre on a point**, the start view, the next report, and a followed point.
- **Zoom.** The wheel and the zoom keys, eased by its logarithm about the
  pointer or the battlefield's centre, within *Maximum zoom in* and *Maximum
  zoom out*; as many notches back return the zoom exactly. A turned view zooms
  about the ground under the pointer at once. A zoom still easing when the view is
  turned, tilted, scrolled or sent elsewhere goes on from where the view then lies,
  and never from the picture last drawn.
- **Orbit.** The orbit drag turns and tilts the view within the camera's range
  (*Unlock camera* widens it); the pan drag moves the turned view along the
  ground; *Invert 3D camera rotation*, *Invert 3D camera pan* and *Invert
  mouse zoom* turn them round. Turning a view whose centre lies past this
  zoom's limits pulls it in, and dragging the turn back puts it where it was.
  The limits hold the ground in the turned view's middle as well as its place, so
  that the classic view can show that ground in its middle too, at the map's edge
  and on uneven ground. That ground comes from the last picture, and only while
  the picture shows the view's present place. A view that rests is pulled again
  only by half as far as the last time or less, so it comes to a stop on any
  ground. Other limits, from a battlefield of another size or another choice of
  *View past the map's edge*, pull it as far as they need.
- **Classic reset.** *Reset view* (`camera.classic-view`) returns to the exact
  classic projection and keeps the ground in the middle of the view there, within
  this zoom's limits, whatever turned, tilted, zoomed or scrolled the view before;
  `camera.unlocked` switches the wider range.
- **Shake.** The offset the game gives for this frame, added to the view drawn
  and never to the place the view rests at.
- **Saved views.** `camera.bookmark-set-N` stores the view, and
  `camera.bookmark-go-N` returns to it, the stored place kept as it was.
- **Chords.** Every pointer role (select, command, pan, orbit, camera pan,
  zoom in and out, the minimap's jump and scroll) is read from the player's
  active key layout, with the scheme's stock chords where a role kept none.
  The match asks the controller which button holds a role.
- **The turned pick.** The map point under the pointer while the view is
  turned, for orders, the cursor and the hover.

The controller never asks which game it serves. It reads a difference only from
the adapter.

## Settings and input

`configure()` takes the player's settings, the same record for every game. The
interface that gives orders with the left button is one of them,
`left_click_orders`; the stock chords of the command and minimap roles follow
it. It is a setting, not a game fact, so the adapter has no member for it. A
game that keeps the choice elsewhere fills that field in the copy it passes,
and passes it again whenever the choice changes.

`configure()` acts on what changed since the last call: a zoom past new limits
eases back within them, and a middle pan ends when its setting goes off. A game
may therefore call it before every event and frame. `use_renderer()` says
whether the renderer can draw a turned view, and how far out its detail reaches.

Input arrives as the engine's own `oa::ui::key_bindings::InputEvent`, which the
active layout is matched against, and a `CameraPointer` with what that event
does not carry: the pointer's place and motion, a trackpad's exact wheel turn,
and the loss of focus. A motion or a loss of focus has no `InputEvent`.

## What a game's adapter must supply

`CameraAdapter` is a record of function pointers and a context, like the
engine's other game seams. Five entries are required:

| Entry | What it answers |
|---|---|
| `play_area` | The battlefield's rectangle in the frame, in frame pixels. |
| `shown_map` | The shown map's width and height in map pixels: the part of the map the game lets the view reach. Zero before a map is loaded. |
| `height_at` | The ground's height in map pixels at a map pixel, as the game's simulation reads it. |
| `scroll_distance` | The map pixels a scroll covers in a frame that took a given time, at the game's own scroll speed (its preference, or what its console set). |
| `start_view` | The map pixel at the view's top-left corner as the battle starts, by the game's own rule, or nothing. |

The rest are optional. "Adding a game" lists each with what leaving it null
means.

## The turned pick

`BattleCamera::pick` asks for the ground the picture draws, `ground_hit`, and a
turned view zooms about the point it gives. Both games answer it from the live
picture they share (`LivePicture::ground_hit`), Kingdoms through its table
(`oa/app/shell/live_picture.hpp`). The controller steps down `height_at` only
where `ground_hit` is null or answers nothing. That step is the fallback for a
frame with no drawn ground, not a second rule for one game.

## What stays with each game

The controller scrolls the view from the pan actions and from the screen's
edges. A game keeps no scroll of its own; it supplies its speed through
`scroll_distance`.

- Total Annihilation: the map's shown size from its TNT file, its height and
  sea level, its match record's camera fields and saved views, its follow and
  report cycling, photo mode, the director's shots, and the pick against the
  drawn ground.
  - The match works out a blast's shake in its record. `step_view_shake` steps
    it once a tick into an offset of its own, with random numbers of its own,
    and the controller takes it through `shake_offset`. The offset halves each
    tick as the game's glide halves it, and its last pixel goes too, where the
    game leaves the view a pixel away.
  - The record's camera fields hold the view drawn, so that a press picks what
    the player sees. The minimap's rectangle, the saves, the match's digest,
    the saved views and the camera network play shares hold the view at rest
    (`resting_camera`, `on_map_camera`).
- Kingdoms: the map's plots and heights, the start entry's view, its report
  marks, the BMP screenshots, and the key table `keys.tdf`.
  - Its glide and its shake are worked out each tick, because the shake draws
    from the match's random numbers. They reach the controller only as values,
    through `followed_point` and `shake_offset`, and never move the view. The
    view drawn goes back into its record through `view_placed`, so the next
    tick's glide starts from it. The record holds a view by how much of the map
    it shows, so Kingdoms has it told again (`tell_view`) whenever a zoom or a
    turn changes that.
  - Its four saved views stay in its own record, whose layout its saved games
    fix, through `store_view` and `recall_view`.

## Adding a game

A new game writes one adapter with the five required entries and passes it to
the controller when its battle starts. It hands the controller the battle's
input events in the order `take_drag`, `take_middle_pan`, `take_wheel`, and
`take_action` for each action a key fired. Each frame it calls `ease_zoom`,
then, unless the battle is paused, `scroll` and `follow`, and `settle` as it
draws; a renderer that draws the turned view tells it the frame's transform
with `note_drawn`. Buttons are numbered as chords number them: left 1, right 2,
middle 3. It adds an optional entry only where
its game needs one:

| Entry | What it answers | Null means |
|---|---|---|
| `store_view`, `recall_view` | Write a saved view to the game's record, and read one back. Supply both or neither. | The controller keeps the four saved views itself for the battle. No saved game holds them. |
| `shake_offset` | The shake this frame, in map pixels. It moves the view drawn (`view_camera()`) and never the view's place (`view_place()`): a turned zoom leaves it out. | No shake. |
| `next_report` | Moves the game's own report cycling on to its next report. | `camera.next-report` is not taken. |
| `view_placed` | Takes the view the controller placed, its shake included, and whether a follow put it there, for game code that reads the camera from a record (the minimap's rectangle, the sight and the sound). | Nothing is told. The game reads `view_camera()`. |
| `game_key_claims` | The game's own key table binds this key, so it keeps the key from a camera action. | No key is kept. |
| `followed_point` | The point the view follows this frame: a unit's, or the next step of a glide. | No follow. |
| `follow_stopped` | Told when a scroll, a pan, a saved view or a zoom of the turned view ends the follow. A game whose own jump ends one ends it itself. | Nothing is told. |
| `ground_hit` | The ground the drawn picture shows at a frame point. | The turned pick steps down `height_at`. |
| `ground_projection` | The transform of the picture that `ground_hit` answers for. A game may aim the view more than once before it draws, so this is not always the last one given to `note_drawn`. | The heights alone hold the turned view's middle within the limits. |
| `view_held` | The view is held where it is (a picture being copied). | Never held. |
| `scripted` | A script or a film moves the view, so no input does. | Never scripted. |
| `input_owned` | A panel, a question or text entry owns the keys and the pointer. | Never owned. |
| `order_armed` | An order or a building is armed, so the select button starts no camera drag. | Never armed. |
| `zoom_range` | A range other than the zoom settings' own (a photo's). | The settings' range. |

A game writes no camera input of its own. A game that needs a camera behaviour
the controller does not have adds it to the controller, for every game, behind
a setting or an adapter entry.
