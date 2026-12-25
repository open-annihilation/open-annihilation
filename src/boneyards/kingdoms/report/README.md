# The score report a Kingdoms online match sends when it ends

After a War Room battle the winner's machine sends one score report for
each listed seat on the shared session. A seat is listed while it is
occupied or it has built units. A loser, a match with no result and an
abandoned battle send nothing. The sender is `send_score_report` in
`src/boneyards/reporter/shared`: the record is this module's `ScoreRecord`.
Which machine sends is `dispatch_listed_scores` in
`oa/netgame/match_records/score_report.hpp`. The match report entry raises
the event; this module supplies the fill and the send.

Target `oa-boneyards-kingdoms-report`, header `oa/boneyards/kingdoms_report.hpp`,
namespace `oa::boneyards::kingdoms_report`.

`fill_score` fills every field. `send_war_room_scores` submits the end
event when the match has a local result and the closed event otherwise.
The War Room extension calls it from `hook_war_room_launch_ended` when a
launched battle ends, before the player has read the page of scores.
`hook_online_pump` calls `print_new_battle_reports`, which prints the scores
and the battle left once the session has recorded the request.

## Fields

| Field | What `fill_score` stores |
| --- | --- |
| kills | the seat's kills, sign-extended |
| losses | the seat's losses, sign-extended |
| total_mana | the low 32 bits of the seat's mana total, or 0 when it has no pool |
| mana_wasted | the low 32 bits of the seat's wasted mana, or 0 when it has no pool |
| current_units | the seat's Current Units |
| peak_units | the seat's units built |
| score | the seat's placement tick divided by 30 |
| total_score | the seat's score |
| winner | 1 when this seat is the local seat of the final report and the match cleared the local link, otherwise 0 |

The request also names the battle's planet, game id and the seat's session
id. The winner's reports are marked last.

## Tests

`boneyards-kingdoms-report` checks the figures `fill_score` stores and that
only the winner's machine sends.

## Not in this library yet

Scores sent during play, and the settings, player and chat reports that
share this session. Those are follow-ups. The session's final score report
is the request above.
