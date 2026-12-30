# app/update

This build's version and package id, when a check for a new release is due,
which channel's feed it reads, the worker that fetches the signed engine
feed, the worker that reports a check to the address the feed names, the
package download, the update centre's one state with its words and
actions, the player's choices, and the plan, state and receipt files the
game and `oa-update` share. The verified bytes are kept under the data
folder. The main thread reads snapshots. Nothing here installs a package.

[build.hpp](include/oa/app/update/build.hpp),
[centre.hpp](include/oa/app/update/centre.hpp),
[check.hpp](include/oa/app/update/check.hpp),
[checker.hpp](include/oa/app/update/checker.hpp),
[choices.hpp](include/oa/app/update/choices.hpp),
[download.hpp](include/oa/app/update/download.hpp),
[offer.hpp](include/oa/app/update/offer.hpp),
[ping.hpp](include/oa/app/update/ping.hpp),
[plan.hpp](include/oa/app/update/plan.hpp) and
[receipt.hpp](include/oa/app/update/receipt.hpp) are the entry points
(`oa::app::update`).

## Entry points

- `this_build` names the version, the release number and the package id
  compiled into this module. `package_id` is the same rule for a platform
  name: `windows-95` when the build is a Windows 95 build, `steam-deck`
  when the platform is `linux-x86_64` and the program folder holds a
  `steam-deck` directory, and the platform name otherwise.
- `read_channel` reads Update channel, Stable unless the preference says
  `testing`, and `run_channel` puts the launch option's channel before it.
  `channel_feed_address` is the feed a channel reads: Stable reads
  `feed_address`, `stable-2.json`, or a test feed, as it is; Testing reads
  `testing-2.json` in the same folder. `Source::channel` is the channel
  the fetched feed must name.
- `read_check_mode`, `write_check_mode`, `read_checked` and `write_checked`
  are the preference values. `check_due` is true only for Automatically:
  at the first check of a run, whatever the age of the last check that
  reached the server, and again an hour after the last automatic check of
  this run began, or when that time is in the future. `automatic_check_starts`
  is that hour at the main menu first and then anywhere, and
  `update_notice_shows` is the main menu, never a match.
- `offer_text` writes the question's title, the size of the offered
  package's zip, or that the release is installed by hand where the offer
  names an install page, and the reassurance. The notes are the release's own
  lines and are not looked up. `notes_paragraph` joins those lines under
  "New in {version}:", one bulleted line each. `offer_wanted` is false at
  or below the release `read_skipped` names. `write_skipped` remembers
  that number.
- `read_pinged`, `write_pinged` and `ping_due` keep the report's hour.
  `ping_body` is the report's JSON: the version, the package id, the
  channel, the install ID, the trigger, `manual` for an asked check, and
  the game that was open, `ta` or `tak`, left out when none was.
  `local_address` is `localhost` or a 127 address, where an unattended run
  or a test feed reports. `build_reports` is true only for a build with no
  version label whose package id is one of `reported_platforms`. `Pinger` posts one report on a worker thread
  with the game's own user agent; nothing waits for it, and `snapshot`
  says whether the server took it.
- `Checker` fetches one feed and its signature on a worker thread. `start`
  does nothing while a check is running. `cancel` asks it to stop, and a
  cancelled check is not a finished one. `snapshot` is the latest result,
  and a failed one says why as `CheckFailure`: the server could not be
  reached, the feed was refused, or this machine could not store it.
  `remember` publishes the offer of the feed an earlier check stored, after
  checking its signature and its channel again, with no request; a feed
  the other channel's check stored is not remembered. A snapshot says
  whether the player asked for its check (`CheckSnapshot::asked`).
- `PackageDownload` fetches one package in steps of a mebibyte, publishing
  the bytes and the rate (`RateMeter`) after each. A match, or the
  player's `pause`, stops it at the next step; `resume` carries on.
  `discard` stops it and deletes what it stored. A package already
  downloaded is checked again and used without a fetch
  (`package_downloaded`). A failure says why as `DownloadFailure`.
- `centre_state` decides the update centre's `Stage` from what the runtime
  gathers in `CentreInputs`, with the `Act`s that stage allows.
  `centre_words` writes its status, detail, the short form for the menu
  pill and the headers, a note, and each action's caption; the install
  action names the route (`install_way`). A page-only release installed by
  hand (`CentreInputs::by_hand`) says so, opens the download page, and
  offers What's new for the release's own page. `step_words` and
  `recovery_steps` write a receipt's steps and the steps that put an
  unfinished recovery right.
- `read_scheduled`, `write_scheduled` and `clear_scheduled` keep the
  release that installs when the game quits; `installs_at_quit` is the
  only test a quit makes. `read_held`, `write_held`, `clear_held` and
  `release_held` keep a release that did not install until the player
  tries again. `read_install_policy` reads Install updates. `clear_skipped`
  takes a skip back.
- `read_plan` and `plan_text` are the plan the game writes for the helper.
  `Plan::channel` is the channel the saved feed was fetched for, written
  only when it is Testing.
  `helper_inherits_open_files` is false: the helper is not given the files
  this process still has open, so it can rename the fonts folder once this
  process has left. `windows_helper_command` is the command line that
  starts it.
  `read_state`, `state_text` and `write_state` are the record of what was
  installed and what was kept. `count_failed_start` counts a start that has
  not reached the main menu, `uncount_quit_start` takes back one the player
  quit, and `start_end` tells how a watched start ended.
- `hand_off_stop` decides whether a quit hands a ready release to the
  helper, from `HandOffFacts` that `read_hand_off_facts` fills from the
  updates directory: a held release, a helper's receipt still running, and a
  receipt that is not the one the run read (`same_helper_run`) each stop
  it. The helper's `journal.json` and a Windows setup's `installer-pending`
  marker (`journal_file_name`, `installer_pending_name`) count only with
  such a receipt.
- `read_receipt`, `receipt_text`, `write_receipt` and `load_receipt` are
  the receipt the helper leaves: its steps, its `Outcome`, the versions and
  the times. `failed_outcome`, `holds_release` and `failure_outcome` read
  and decide outcomes. This module does not install a package.

## In a running game

`UpdateFlow` ([flow.hpp](include/oa/app/update/flow.hpp); `flow_question.cpp`,
`flow_install.cpp` and `flow_check.cpp`), in the library `oa-app-update-flow`,
is the way of a new release in a running game, one implementation for both
games. It keeps what it knows in an `UpdateRecord` and stands in an
`UpdateGame`, which says where the player is, holds the preferences and the OA
layer, and does what only the game can. Total Annihilation's
[runtime](../../totala/app/README.md#updates) gives it that game, and
`ShellUpdates` gives it Kingdoms (below). [docs/updates.md](../../../docs/updates.md)
says what the player sees. Every screen reads one state, so the menu pill, the
update centre, the prompts, Settings › Updates and the headers name one state
with one size.

- **The state.** `UpdateFlow::centre_now` gathers `update::CentreInputs`
  (the check's snapshot and its failure, the offer, the skipped, held and
  scheduled releases, the download's snapshot with its bytes and rate, the
  route, `--updated-from` and `--rolled-back-from`, the state file's
  confirmation and kept version, and the helper's receipt) and returns
  `update::centre_state`: one stage, its versions, its bytes, its percent
  and the actions it allows. The size is the file the route downloads.
- **The actions.** `UpdateFlow::take_action` carries out one: Check
  now starts a check; Download update starts the download, or opens the
  release's page where this copy cannot install it; Pause and Resume stop
  and carry on the download; Cancel download discards it, keeping nothing,
  and takes back its schedule; Install when I quit writes the schedule;
  the install-now action, named for the route, writes it and quits;
  Don't install when I quit clears it; Skip this version and Try this
  version write and clear the skip; Try again clears a held release and
  starts the download again, or checks again after a failed check; Show
  details shows the recovery screen; Show the log opens the updates
  folder; Open the release page opens the release's page, and Open the
  download page, for a release installed by hand, the feed's install page;
  What's new opens the release's own page;
  Roll back… asks the roll back question; Keep it ready and Later change
  nothing. Each preference written is flushed at once.
- **The update screens' header** (`update_header`): every update question
  reads "OPEN ANNIHILATION" then its second word, as Settings' header does:
  "VERSION {version} AVAILABLE" on the offer, the system-wide copy's notice
  and the packager's, "VERSION {version} READY" on the ready prompt, and
  "UPDATES" on the update centre, the recovery screen, the roll back's
  question, Back on, the Updated notice, the move to Applications and the
  page a Steam Deck names, whose state's words are their lead.
- **The offer** (`flow_question.cpp`, the question `prompt`, its
  buttons `skip`, `later` and `update`) asks at the settled main menu, and
  waits through a match, Settings and a message box: the header OPEN
  ANNIHILATION VERSION {version} AVAILABLE, the size, the release's notes in a What's new box and
  the reassurance; Skip this version (quiet, at the left), Later (Escape)
  and Download update. A release installed by hand (`feed::Offer::by_hand`:
  this copy is below the package's or the release's `from` and the feed
  names an install page) says so in place of the size, leaves out the
  match's pause, and its last button is Open the download page. A release
  held after it failed to install, and one already downloaded, do not ask.
- **The menu pill** (`update-pill`, not modal) shows the update centre's
  short form at the main menu's top right, clear of the game's own
  buttons, or under the OA buttons while an extension's overlay has put
  them at the top; it hides off the main menu, in a match and under a
  modal screen. It shows while a download moves ("0.8.8 · 41%", its bar
  and Pause), is paused (its bar amber and Resume), is being checked, is
  ready (Install…, which asks the ready prompt again), is scheduled
  (Change) or stopped (Try again). A press on the pill opens the update
  centre, a question (`update-centre`) with the state's heading as its
  lead, its detail, the bar, its note and its actions as buttons, the first in the
  accent, then Close; it follows the state while it shows, Pause turning
  into Resume.
- **The ready prompt** (`ready-update`) asks once a download is ready: a
  callout "Downloaded and checked · {size}", a box listing the three
  answers with their notes, and Keep it ready (Escape, `keep-ready`), the
  install-now action (`restart-now`: Install and restart, Open the
  installer on the macOS installer route, Close the game on a Steam Deck)
  and Install when I quit (`when-i-quit`, marked). A quit installs only a
  release scheduled for it, or `--update-and-quit`
  (`UpdateFlow::hand_off_requested`); quitting otherwise never installs. Nor
  does a quit hand a release over (`UpdateFlow::hand_off_stopped`,
  `update::hand_off_stop`) while the release is held, while a helper's
  receipt is running and under ten minutes old, or when the receipt is not
  the one this run read at its start or showed at the menu: a helper that
  another copy of the game started has run since. That copy may have
  scheduled the same release, and its helper may have left the files
  half-moved; a second hand-off would try the same files again. The copy
  closes as usual and starts nothing. Its schedule is taken back as the
  recovery screen takes it back: a release that helper could not install
  is held, and one it installed is spent; a helper still at work keeps it.
  The next start shows that helper's receipt once, as it shows any. A
  journal or a setup's marker that came with the receipt this run read is
  left for the next helper, which puts it back before it moves anything.
- **The recovery screen** (`update-receipt`) shows a receipt the helper
  left that did not end well, once, at the first settled menu: the
  outcome's words as its lead, a callout, What happened with each step
  marked done or failed, To put the game right where recovery did not
  finish, and Show the log, Try again where the release can be tried again,
  and Continue (`ok`). It marks the receipt shown, holds the release and
  takes back its schedule. The Updated notice (`updated-notice`, a
  question with OK alone, `ok`) says once that this start replaced an
  older version.
- **The roll back's question** (`update-previous`,
  `settings::updates::roll_back_question`) shows what comes back and what
  stays as it is, a caution, and Cancel (marked) and Roll back and restart
  (a danger button), which quits for the helper to put the kept version
  back.
- **Settings › Updates.** Each frame `UpdateFlow::paint` fills the
  page's card from the state: "Installed {version}", or "Installed
  {version} · Testing channel" while the run reads the testing channel, the heading, the
  detail, the bar and its paused look, the note and the actions as buttons
  (Roll back… stays Previous version's; Later and Keep it ready, which ask
  nothing of a page that stays open, are left out); a card's button
  returns `DialogAction::update_action` with `Dialog::update_act`, which
  the host hands to `UpdateFlow::take_button`. It also fills Updates' badge in
  the section list ("41%" while a download moves or is paused, "ready"
  while a release is ready or scheduled, `Dialog::updates_badge`), and
  `UpdateFlow::header_note` gives the pill's words to Settings' header and the
  Library's.
- **While Kingdoms plays** `ShellUpdates` ([shell_updates.hpp](include/oa/app/update/shell_updates.hpp)) runs the same
  check on the same schedule (`UpdateSchedule`, [schedule.hpp](include/oa/app/update/schedule.hpp)) and
  the same flow. Kingdoms reaches it by `GameServices::updates`: each frame it
  says where it stands and which layer its windows show on
  (`game_switch::UpdateScene`), and it closes when `tick` asks it to. The
  run loop then stores the game played last and calls
  `ShellUpdates::finish`, which hands the release or the way back to the
  helper.
- **The report of a check** (`UpdateFlow::follow_check`): both games send it
  when the feed names an address for it. `UpdateGame::reported_name` is the
  game it names, `ta` or `tak`, for reference only.
- **The start after it** (`restart_arguments`, [start_count.hpp](include/oa/app/update/start_count.hpp))
  names the game only when the command line named it; any other start goes to
  the game played last by itself. macOS and Windows count an unconfirmed start
  of either game (`guard_unconfirmed_start`), and either game's main menu
  confirms it.

## State

Each worker keeps one job and one snapshot. The verified feed and its
signature, the downloaded package, the state file and the receipt are
files under `<data>/updates`. The mode, the time of the last check that
reached the server, the skipped, scheduled and held releases and Install
updates are preference values. The runtime holds the workers for the run.

## Invariants

- The feed's address is `feed_address`, or `testing-2.json` beside it on
  the testing channel. A test feed replaces it for one run. An empty key
  list means the engine's pinned keys.
- The feed is fetched over https with the system's TLS. When that brings no
  HTTP answer (no TLS, a refused certificate, a wrong clock, a blocked
  port), the feed and its signature are asked for at the same address over
  http. An answer over https, whatever its status, is final. A test feed is
  read at its own address only.
- An older feed that verifies replaces a newer stored one. The feed carries
  no number or date of its own, so a feed that withdraws a release looks
  the same as an old one sent again.
- A check is reported only after its feed verified, to the address that
  feed names, once a check and at most once an hour. The report never
  holds up the check, and a failed one changes nothing.
- The worker sends the game's own user agent, over https an
  `Accept-Language` of `*` in place of the player's languages, and no
  query. It does not fetch the signature unless the feed came back whole.
- `check_feed` runs only on those two responses. `choose` runs only on an
  accepted feed. The files are written only after the feed verifies, and
  not when the check was cancelled first.
- A check that reached the server reports `checked_at`. A failure to
  resolve, connect or finish in time does not, and neither does a cancel.
- The first automatic check of a run is at the settled main menu, whatever
  the age of the last check that reached the server. Another starts an hour
  after that one began, including during a match, and a release found there
  waits for the next main menu. A failed check is tried again at the next
  hour. Never makes no request. Starting a match still cancels a check that
  is waiting, because the load can outlast it.
- Quitting installs only a release scheduled for the quit
  (`installs_at_quit`). Keeping a package ready schedules nothing.
- A quit before the main menu is not a failed start; only a start that
  crashed, or stopped with an error, stays counted.

## Tests

`app-update-build` covers the package id, including Windows 95 and the
Steam Deck folder, and `this_build` against the version compiled into the
test. `app-update-check` covers when a check is due, including the first
menu and the hour, the preference values, and a `Checker` against a feed
served on 127.0.0.1: an offer, a release already running, a remembered
stored feed, a missing feed, a refused feed, a check that runs out of
time, and a cancel, with each failure's kind; an https feed read over http
when TLS fails, refused there when its signature is wrong, and a test feed
that is not; the channel's word, the
launch option over the setting and each channel's address; the testing
channel's feed fetched from testing-2.json, each channel's feed refused as
the other's, and a copy back on Stable that is offered nothing until a
newer stable release; and the report's hour. `app-update-ping` covers the
report's body, which builds report, which addresses are this machine's,
one report posted to a local server with its type and user agent, a
refused and an unanswered report, and one report at a time.
`app-update-plan` covers the plan and state texts and the refusals: an
unknown format, route or channel, a relative path, an empty program, and a
title or line that is too long, and a plan for the testing channel. `app-update-download` covers the download against a
local server: a resume, a match's pause, the player's pause and resume, a
cancel that keeps nothing, a package already downloaded, and each
failure's kind. `app-update-centre` covers the state each set of facts
gives and its actions, the English words, the route's install words,
scheduling and taking it back, Later kept apart from Skip, a held release,
each failure's words, a release installed by hand, the time left and the
rate. `app-update-offer` covers the question's words, a release installed
by hand, the notes and the skip. `app-update-receipt`
covers the receipt's names, outcomes, round trip, refusals and file, the
state file's quit marker, and when a quit hands a release over: the
receipt the run read, a failure another copy's helper left with or without
its journal and marker, a receipt running then and failed now, a helper at
work and one cut short, a held release, and the facts read from a folder.

## Limitations

- The channels are `stable` and `testing`.
- `rollout` and the oldest version that may play online are not acted on.
  That waits for 0.9.
