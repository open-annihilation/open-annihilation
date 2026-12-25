# Battle reports Kingdoms sends

A battle's settings, its players and their score reports on the shared
session. Kingdoms passes its own records.
The numbered fields are that record's, in the order the record lists them.
Which machine sends, and which seats, is the decision in
`oa/netgame/match_records/score_report.hpp`, which both games call.

Target `oa-boneyards-reporter-shared`, header `oa/boneyards/score_send.hpp`,
namespace `oa::boneyards::score_send`.

`send_score_report` reads the record and `send_score_fields` places those
fields on the score report. `send_settings_fields` and `send_player_fields`
send the settings and one player, whose fields can be texts too. A battle the War Room launched sends Kingdoms'
record through `send_war_room_scores` in `src/boneyards/kingdoms/report`.

## Tests

`boneyards-reporter-shared` sends a record of its own and checks the request
text the session records.
