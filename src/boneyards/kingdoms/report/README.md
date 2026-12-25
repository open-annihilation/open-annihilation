# What a Kingdoms online match tells the service

When the host of a War Room battle presses Play, its machine sends the
battle's settings once and then one report for each player. While the battle
is played the host sends the scores of every listed seat about once a minute,
none of them marked last and none with a winner. After a War Room battle the winner's machine sends one score report for
each listed seat on the shared session. A seat is listed while it is
occupied or it has built units. A loser, a match with no result and an
abandoned battle send nothing. The sender is `send_score_report` in
`src/boneyards/reporter/shared`: the record is this module's `ScoreRecord`.
Both games use `dispatch_listed_launch` to send the host's settings and players
and start its clock. They use `dispatch_listed_scores` for scores. Both are in
`oa/netgame/match_records/score_report.hpp`. The match report entry raises
the event; this module supplies the fill and the send.

Every request names the gathering the battle was hosted in, which is what the
launch reply gives as its area. In the Crusades too that is the gathering of
the territory's war room, not the territory.

Target `oa-boneyards-kingdoms-report`, header `oa/boneyards/kingdoms_report.hpp`,
namespace `oa::boneyards::kingdoms_report`.

`fill_score` fills every field. `send_war_room_scores` submits the end
event when the match has a local result and the closed event otherwise.
The War Room extension calls it from `hook_war_room_launch_ended` when a
launched battle ends, before the player has read the page of scores.
`send_war_room_battle` is called from
`hook_war_room_battle_started` and `send_war_room_scores_so_far` from
`hook_war_room_battle_scores`. `hook_online_pump` calls
`print_new_battle_reports`, which prints the start, the scores and the battle
left once the session has recorded the request.

## The settings

| Field | What it says |
| --- | --- |
| lockOptions, tournament | what the launch reply names |
| mission | the map, as the battle room lists it |
| playerlimit | the launch's limit, or 10 when it names none above one |
| playercount | the players in the room |
| max_units | the room's unit limit |
| deathopt | 1 when a monarch's death beats their player, 2 when not |
| location | 1 for fixed places at the start, 2 for places drawn by lot |
| watching | 1 when nobody may watch, 2 when the battle can be watched |
| map_revealed, use_script | 1 or 0 |
| los | always 1, whatever the room's line of sight |

A player's report names their session id, name, side and team; a player of
no team has team 0.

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

The request also names the battle's gathering, game id and the seat's session
id. The winner's reports are marked last.

## Tests

`boneyards-kingdoms-report` checks the figures `fill_score` stores and that
only the winner's machine sends the last scores, and compares the texts of a
battle's start with those recorded from the original game.

## Not in this library yet

The chat reports that share this session.
