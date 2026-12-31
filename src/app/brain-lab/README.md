# brain-lab

Brain Lab for both games: a match where computer players fight while a person
watches, edits a brain and reloads it as the match runs. The guide is
[docs/brains/brain-lab.md](../../../docs/brains/brain-lab.md).

| Header | Holds |
| --- | --- |
| `oa/app/brain_lab.hpp` | a setup and its file, when a match ends, the lines a headless match prints |
| `oa/app/brain_lab/setup.hpp` | the setup's window and its map's preview |
| `oa/app/brain_lab/streams.hpp` | a windowed match's console lines, samples, timeline, marks, shapes and pauses |
| `oa/app/brain_lab/inspector.hpp` | a unit as the inspector shows it, and its rows |
| `oa/app/brain_lab/editor.hpp` | the editor's files and buffers, and the Workbench copies |
| `oa/app/brain_lab/panels.hpp` | the panels' layout and drawing |

Nothing here reads a match or names a game. A game reads its own match and
hands over the lines, samples and units the lab shows.
