# Brain Lab desk

Brain Lab over a running game, for every game: the setup screen the Library
opens, the panels over the battlefield, the clock with its pause, step, run to
a tick and replay to a tick, the unit inspector, the editor with its Workbench
copies, the reload of a brain in the running match, and what the brains draw.

`BrainLabDesk` holds all of it. A game makes one, fills a `BrainLabHooks`
(`brain_lab_desk/hooks.hpp`) with its answers, calls `advance` once a frame,
and hands over what each tick made. The desk asks the game to start, pause and
play its match; it never reads a game's own records. The parts that need no
window are in [brain-lab](../brain-lab/README.md).
