# Reporter

The settings, players and scores posted for a battle the overlay launched.

## Entry points

`oa/boneyards/reporter.hpp`. The library is `oa-boneyards-reporter`. The
extension's `boneyards_report.cpp` feeds it.

## State

Reads the match events network play reports. Writes the report the lobby
receives. A battle the overlay did not launch is not reported here.

## Invariants

The report follows network play's extension API, version 2. Text in the
report is UTF-8. After sending the players, the host counts down from 60
in whole seconds on the steady clock. A second at zero sends the scores
and restarts the countdown. A late frame sends at most one set of scores.
The winner sends the final scores separately.

## Tests

`boneyards-reporter`.

## Limitations

It does not open a connection of its own. The client sends what this builds.
