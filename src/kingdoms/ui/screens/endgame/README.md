# Kingdoms victory and defeat screens

Target `oa-kingdoms-ui-screens-endgame`, header
`oa/kingdoms/ui/screens_endgame.hpp`, namespace
`oa::kingdoms::ui::screens_endgame`.

- `tdf_load_campaign_outcome` opens Defeat or the victory panel named by
  the viewing seat's side. A campaign win plays the chapter's ending first.
  The last chapter sets a win or loss flag and leaves the saved mark alone.
  Earlier chapters record the one-based chapter number when the mark is
  behind it. Winning at the current mark writes the summary again.
- `ui_fill_replay_score` fills up to eight groups without gaps, omitting
  seats with no units built. A campaign shows just the local seat. Elapsed
  time counts 30 ticks per second. Proceed's help describes the next action.
- `video_play_end_movie` handles MainMenu and Proceed. Proceed replays a
  lost chapter, advances the book, plays the ending and credits, reopens
  the skirmish room or returns to the multiplayer session or game list.
  A launcher can supply its own help text and hide MainMenu.

The battle HUD owns the separate VictoryText and DefeatText overlays.
Neither has child controls. All three panel routines have bodies.

The match owner supplies the game, mission, launch settings, desktop store,
screen and movie services through `Results`. Its screen loader must populate
the window tree before score filling. The campaign owner provides the current
book, chapter count and save services. The desktop provides logo images,
the book constructor and the session exit. Proceed in a skirmish asks for
the single-player room, which the application opens.

A live skirmish keeps its battle and player records until the player leaves
the score panel. The battle draws the text overlay and waits before the
panel opens. The score panel uses the final seats, settings and map.

An owner starting the app at the end of a skirmish can pass a `MatchFinish`
to `Launch::finish` before the finish wait starts. It borrows the game,
mission, settings, player resolver, desktop and last picture without the
cursor. The owner reports the outcome and map. The desktop's current panel
is the playfield. The app retains the picture while the HUD text is up.

An input file can supply a two-seat position to the same finish path.
This example supplies each player's own statistics and elapsed ticks.

```json
{
  "skirmish": {
    "side": "Ara", "map": "Castle", "localUnits": 0, "enemyUnits": 1, "tick": 1320,
    "players": [
      {"name":"Player","side":"Ara","colour":0,"built":1,"kills":0,"losses":1,"ticks":1170,"score":0},
      {"name":"AI Stephen","side":"Tar","colour":1,"built":3,"kills":0,"losses":0,"ticks":1320,"score":0}
    ]
  },
  "steps": []
}
```

One army must be gone. A file without player statistics opens the result
without score rows. For these inputs the app draws the installed map's
ground once, using Castle when the map is omitted. It does not simulate play.

The first frame shows the HUD text. The finish clock advances at 30 steps
per second. Once it passes the deadline the frame pump opens the score panel.
At frame 94 a click at (88,432) opens MainMenu1 and one at (552,432) gives
the skirmish room the desktop. It is the same room that Play the Machine
opens. After a battle it has the seats, map, rules and list position the
battle was started with, and other names for the computers, whether the
player comes back with Proceed or leaves the battle by its menu and presses
Play the Machine again. Previous or Escape returns to MainMenu1, and the next
room starts anew.

`kingdoms-ui-screens-endgame` checks the score columns, time boundaries,
progress files and button effects. `kingdoms-ui-screens-endgame-data` reads
the eight installed screen files, exercises the six panels' controls and
checks that each text overlay attaches to the battle desktop. It also runs
the app through both destinations for each panel with pointer events for
all 444 controls. It checks the displayed names, times, scores, hover help,
menu, room and dialog, and draws a banner on a match owner’s frozen frame.

`kingdoms-app-finish` checks that an incomplete or already armed handoff
is refused. `kingdoms-app-finish-data` checks seat limits and plays both
outcomes on Inner Circle through the wait, score panel and button press.
It compares the room's picture before the battle with the one after a win, a
defeat and a battle left by its menu, and starts another battle from it with
another map and side. It also cancels a Settings edit, exits to the
multiplayer browser and checks that a new setup after Previous starts with
its own seats.
