# Updates

Open Annihilation can look for a new release of itself. A newer release is
only offered. Nothing is downloaded or installed unless you ask, and that
install is separate from the check.

## What is checked

The check reads the published feed of the channel you are on: the list of
releases, and the signature beside it. The signature is checked against the
keys this build pins before any release in the list is considered. A file
that does not verify is discarded, and so is one that names another channel
than the one asked for. Unless you choose otherwise the channel is the
stable one ([The testing channel](#the-testing-channel)).

The feed is read over HTTPS. A computer whose HTTPS cannot reach the
server, such as Windows XP, one with old certificates or one whose clock is
wrong, reads it over plain HTTP instead. The signature is checked in the
same way, so a feed read over HTTP cannot be forged; but someone who
controls the network can hold back the newest list by sending an older one,
or by blocking HTTPS first.

The version you are running, and the kind of package it is (this computer's
platform, a Windows 95 build, or a Steam Deck package when that folder sits
beside a Linux build), decide whether a release in the list is newer and
has a package for you.

## In Kingdoms

A new release is of the program, which plays both games, so everything on
this page holds while Total Annihilation: Kingdoms plays too: the question
at its main menu, the pill at the menu's top right, the download, which
pauses during a battle, the install, the notices after it and Roll back….
The settings, a downloaded package and the kept version are shared, so what
one game began the other goes on with. An install or a roll back starts the
game you were playing again.

## The testing channel

A release can go to a testing channel before players get it, so that it is
tried on a few copies first. A testing release may be unfinished. Most
players never need it: the stable channel is the default, and every release
reaches it once it has been tried.

To read the testing channel, open Settings › Developer and set **Update
channel** to **Testing**, then press OK; the game looks at that channel at
once. The row takes a change whether Developer Mode is on or off. For one
run only, start the game with `--update-channel testing`
([the command line](command-line.md)). While a copy reads the testing
channel, the card on Settings › Updates says so: "Installed 0.8.12 ·
Testing channel". Everything else works as on the stable channel: the same
signature check against the same keys, the same downloads, the same
install and the same roll back.

Set Update channel back to **Stable** to leave. Nothing is put back: a copy
running a release only the testing channel offered is offered nothing
until the stable channel has a newer release, and then updates as usual.
The setting is `open-annihilation.update-channel`, `stable` or `testing`.

## When

The first settled main menu of a start looks for a release when Check for
updates is Automatically, whatever the age of the last check. While the
game runs, another look starts an hour after the last automatic check of
this run began, at a menu, in a match or in a dialog. The fetch stays in
the background and does not hold up a frame. What it finds is shown as the
main menu shows it, never over a match: a new release found during a match
waits for the next main menu. A check that fails is tried again at the
next hour, not sooner. The time of the last check that reached the server
is still remembered.

It does not run before the welcome at the first main menu is finished. It
does not run in an unattended start, or a headless check, unless that start
was given a feed to read.

Check for updates at Only when I ask does not run on its own. Never never
makes a request.

## Settings

Settings › Updates opens on a card that says where an update stands, in
the words of [Where an update stands](#where-an-update-stands): "Installed"
and the version you are running, the state, a line of detail, a bar while
a download moves or is paused, the state's actions as buttons, the first in
the accent, and a note under them. Up to date offers **Check now**; a
release that is out, **Download update** and **Skip this version**; a
download, **Pause** and **Cancel download**, or **Resume** while it is
paused; a ready release, **Install when I quit** and the action that
installs now; a scheduled one, **Don't install when I quit** and the same
action; a skipped release, **Try this version** and **Check now**; a
failure, **Try again**, with **Cancel download** after a download that
stopped and **Show details** where a receipt says what happened
([The receipt](#the-receipt)). While a check runs the card has no button. The card's buttons act at once and the dialog stays open.
A copy that cannot replace itself keeps Check now, and the card says who
updates it
([Copies a package manager updates](#copies-a-package-manager-updates)).

Under the card:

- **Download automatically**, Off unless you turn it on. Off, OA asks
  before it downloads a release.
- **Check for updates**, Automatically, Only when I ask, or Never.
  Automatically is the check described above. Only when I ask runs a check
  only from Check now. Never makes no request: the card says "OA never
  checks" and offers no Check now.
- **Install updates**, Ask each time or When I quit. When I quit schedules
  a ready release for the quit without asking.
- **Previous version** and the kept version, with **Roll back…**, while a
  version is kept ([Rolling back](#rolling-back)).

The three choices take effect when you press OK, and Cancel leaves them as
the dialog opened with them. The hint under Check for updates says what the
choice you have made does. While it is Never, Download automatically and
Install updates are locked and say "Needs update checks". Settings in
Kingdoms has the same page, and it does the same things there. While a
download moves or
is paused the section list shows its share beside Updates, as "41%", and
"ready" while a release is ready or scheduled.
[Settings › Updates](settings.md#updates) lists the rows.

## The menu's pill and the update centre

While a package downloads, is paused, is being checked, is ready or is
scheduled, a pill at the top right of the main menu says so, in the short
form of the state, with one button:

| The pill reads | Its button |
|---|---|
| "0.8.8 · 41%", with a bar | **Pause** |
| "0.8.8 · paused", with an amber bar | **Resume** |
| "0.8.8 is ready" | **Install…**, which asks the ready prompt again |
| "0.8.8 installs when you quit" | **Change** |
| a download that stopped | **Try again** |

A press anywhere else on the pill, or on Change, opens the update centre:
the state, its detail, the bar, the note and the state's actions as
buttons, such as Pause, Resume, Cancel download, Don't install when I quit
and the action that installs now, and **Close**. It follows the state while
it is open, so Pause turns into Resume and the bar moves. The pill shows
only on the main menu, never in a match, and hides while a window is open
over the menu. Where an extension has moved the OA buttons to the top of
the menu, the pill sits under them.

## What is sent

Two requests ask for the feed and for its signature. Each uses the game's
own user agent, `OpenAnnihilation/` and the version. There is no query
string, no cookie and no install ID, and no header says anything about you:
over HTTPS the language asked for is always `*`.

When the signed feed names an address for reports, the game then reports
the check there, once a check and at most once an hour, in one more
request: a POST with the game's user agent and this, and nothing else:

| Member | What it holds |
|---|---|
| `version` | The version you are running, such as `0.8.12`. |
| `platform` | The kind of package it is, such as `macos-universal`, `windows-x64`, `windows-95` or `steam-deck`. |
| `channel` | `stable` or `testing`. |
| `install_id` | The install ID of the registry the feed names, or empty. |
| `trigger` | `manual` for Check now, `automatic` otherwise. |
| `game` | Optional: the game that was open, `ta` for Total Annihilation or `tak` for Kingdoms. Left out when no game was open. |

`game` is for reference only. A release is the same for both games, and the
check, what it offers and the install do not depend on it.

The install ID is the one downloads from that registry already send
([the install ID](downloads.md#the-install-id)). It is sent only while that
registry's **Install ID** is on in Settings › Downloads and an ID has been
made; turned off, the report carries none, and a report never makes one.
The game does not wait for the report, and a report that fails changes
nothing: it is written to the log and the check goes on as before. The
address comes only from the signed feed; an unattended or headless run,
and one given a test feed, reports only to this machine. A build whose
version has a label, such as a development build, and a build no release
package is made for, such as iOS, never report. Check for updates at
Never makes no request at all, so it sends no report either. Both games
make the same check and send the same report, and share its hour: a check
in one within an hour of a report from the other is not reported.

## What is kept

When both files verify, they are stored under the data folder in
`updates/feed.json` and `updates/feed.json.sig`, whichever channel they
came from. They are written only
after they verify. A check that cannot find the server, or runs out of
time, leaves the stored files as they were and tries again on a later
start. A check that reached the server, including one whose feed was
refused, waits a day before the next automatic check.

The time of the last report is kept as `open-annihilation.update-pinged`
in the preferences, so the next one waits out the hour.

The first main menu of each start reads the stored feed again, with no
request, and checks its signature and its channel as a fetched feed is
checked; one stored on the other channel is not read. A release it offers
is offered again, so LATER asks again at the next start, and a
package already downloaded for it is found. Check for updates at Never
reads nothing.

## Where an update stands

The menu's pill, the update centre, the prompts, Settings › Updates and
the headers of Settings and the Library read one state, and show the same
words and the same size for it:

| State | Words |
|---|---|
| Checking | Checking for updates… |
| Up to date | Up to date |
| A release is out | {version} is out |
| A release is out, installed by hand | {version} is out. You have {current}. This version is installed by hand. |
| Skipped | {version} is skipped |
| Downloading | Downloading {version}, with the bytes, the share and the time left |
| Paused by you | Download paused |
| Paused by a match | Paused during a match. Downloads pause during a match and carry on after it. |
| Checking the download | Checking the download |
| Ready, nothing scheduled | {version} is ready |
| Ready, installs when you quit | {version} installs when you quit |
| Installing | Installing {version} |
| Finishing | Finishing the update to {version} |
| Updated | Updated to {version}, from the version before |
| Back on the kept version | Back on {version} |

A check, a download or an install that fails says which way it failed:

| Outcome | Words |
|---|---|
| The server did not answer | Could not connect. Try again later. |
| The signature, or the downloaded file, was refused | The update could not be verified. There is no way past this check. |
| Stopped before any file moved | Not installed. {version} is unchanged. |
| You declined the system's permission prompt | The update was cancelled. |
| A step failed and every change was undone | The update failed. {version} was put back. |
| Putting the files back did not finish | Recovery could not finish. |

The header beside the version shows the short form, the pill's words,
while a package is downloading, paused, being checked, ready or scheduled,
such as "0.8.8 · 41%" or "0.8.8 installs when you quit". Where those words
would run into the title, as in Settings on a 640 by 480 window, Settings'
header leaves them out.

## The prompt

Every update screen has the header Settings and the Library have: "OPEN
ANNIHILATION" in the header's first colour, then the screen's name in its
second, and Settings' buttons in its footer, the main one lime. The offer
reads "OPEN ANNIHILATION VERSION {version} AVAILABLE", the ready prompt
"OPEN ANNIHILATION VERSION {version} READY", and the update centre, the
receipt, the roll back and the notices after a start "OPEN ANNIHILATION
UPDATES", with the state they tell of (as "Downloading {version}") as the
first line under the header.

When a check has verified a release this build has not skipped, the main
menu asks: "OPEN ANNIHILATION VERSION {version} AVAILABLE", then "You have
{current}. The update is {size}." The size is the file this copy would download: the
installer where this copy installs from one, the zip otherwise. It is the
Library's size, in binary KB and MB, and the pill, the update centre and
Settings › Updates name the same figure. The release's notes stand in a
What's new box, one note a line with its bullet, in the language the game
is showing; notes the language does not have are shown in English. Under
them the question says your saved games, settings and mods stay as they
are, and that downloads pause during a match and carry on after it.

The buttons are **Skip this version**, at the left, **Later**, which
Escape answers, and **Download update**. Where this copy cannot install
the release, the last button is **Open the release page**, which opens the
release's page from the signed feed. On a Steam Deck in Game Mode, where
no browser opens, the question names the page instead of opening it. A
release that names no page opens the releases page on the project's site.

A release may name the oldest version that updates in place, for every
platform or for one platform's package. A copy older than that is not
offered the download. Where the signed feed also names a page to install
from by hand, the question says "You have {current}. This version is
installed by hand." in place of the size, keeps the release's notes and
that your saved games, settings and mods stay as they are, and leaves out
the line about matches, since nothing is downloaded. The last button is
**Open the download page**, which opens that page from the feed.
Settings › Updates shows the same words, with Open the download page,
**What's new**, which opens the release's own page, and Skip this version.
Where the feed names no such page, the copy is offered the release page as
above.

The question waits while a match is being played, while Settings is open,
or while a message box is open. It does not take a match's input. A match
that starts while it is open closes it, and the next settled menu of that
start asks again.

Skip this version stays quiet for that release and every older one. A newer
release asks again. The number is `open-annihilation.update-skipped`, and
Try this version on Settings › Updates forgets it. Later writes nothing and
asks again at the next start. The question is asked once a start, whether
the check ran on its own or you asked.

A release that did not install, as the receipt below says, does not ask.
It waits until you choose to try it again. A release whose package is
already downloaded asks with the ready prompt instead.

Download update downloads the package into `updates/<release>/` under the
data folder. Downloading and installing are separate choices: a downloaded
package is never installed until you say when. A download that stops
continues from the bytes already stored, and the game tries each mirror in
the feed in order. It pauses while a match is being played and continues
when you leave. **Pause** on the pill or in the update centre holds it
until you press **Resume**. The file is ready only when its size and
SHA-256 match the feed. A package an earlier start downloaded is checked
against the feed again and kept ready; one that no longer matches is
fetched again. **Cancel download** deletes what the download stored, so
nothing half-downloaded is kept, and the release is offered again.

Download automatically is off unless you turn it on in Settings › Updates.
While it is on, a release that can be installed here starts downloading by
itself at the settled main menu, and the ready prompt is the first
question.

The prompt reads "OPEN ANNIHILATION VERSION {version} READY", over a line
that says it was downloaded and checked, with its size, and a box, When
should it go in?, that lists the three answers with what each does. The
buttons are those answers, in the update centre's words, Install when I
quit in the accent:

- **Keep it ready**, which Escape answers, schedules nothing. The package
  stays, quitting installs nothing, and the prompt asks again at the next
  start.
- **Install when I quit** schedules this release. The choice is stored
  (`open-annihilation.update-install-on-quit`), the header says "{version}
  installs when you quit", and the next normal quit writes the plan and
  starts `oa-update`, in this start or a later one. Taking it back leaves
  the package ready.
- The third button installs now, and names the way this copy installs:
  **Install and restart** where the helper swaps the files and starts the
  game again (the Windows installer adds "Windows asks for permission."),
  **Open the installer** where macOS Installer puts the release in
  Applications, and **Close the game** on a Steam Deck, where the version
  installs the next time you start Open Annihilation and the helper does
  not start the game.

Quitting any other way never installs. The action that installs now on
Settings › Updates and in the update centre installs now as well, and
Don't install when I quit takes a schedule back. Where this copy has no
route, Open the release page opens the release page as before. With
Install updates at When I quit (`open-annihilation.update-install` set to
`when-i-quit`), a ready release is scheduled for the quit without asking.

The first settled main menu of a start that names `--updated-from` with an
older version shows "Updated to {version}" once, with OK. When the saved feed has
notes for that version, they are listed under "New in {version}:", one
note a line with its bullet. While a version is kept, that notice also
says so, and that Settings › Updates takes you back to it.

## The receipt

The helper writes `updates/receipt.json` as it works: each step, whether
it finished or failed and why, the outcome, the versions and the times.
It rewrites the file after every step, and names the outcome before it
starts any version of the game, so a run that is cut short still leaves
what it had done. The first settled main menu of the next start reads it
and shows it once.

An install that did not put the release in place shows a recovery screen
that leads with its outcome, in its own words (see
[Where an update stands](#where-an-update-stands)). A line under that
says your saved games, settings and mods stay as they are where the
version you had was put back, or, in red, that some files were left
half-moved where recovery did not finish. What happened lists each step
with a tick or a cross and why it failed; where recovery did not finish,
To put the game right lists the steps that would. The screen ends with
"{version} waits until you choose to try again." and three buttons:
**Show the log**, at the left, **Try again** where the release can be
tried again, and **Continue**. The same screen is the update centre's Show
details.

The release is then held: it is not offered, downloaded or installed by
itself, and a scheduled install is taken back, until you press Try again
here, on Settings › Updates or in the update centre
(`open-annihilation.update-held`).

With more than one copy of the game open, each copy hands a release to
the helper only while nothing has changed since it started or since it
showed you a receipt. A copy you close after another copy's quit started
the helper, while that helper is at work or after it has finished, closes
without starting anything: a release that helper could not install is
held in that copy's settings too, and one it installed is no longer
scheduled. The next start shows how that helper's run went, once. A newer release is offered as usual. A
receipt the helper left running for ten minutes was cut short and reads as
recovery that could not finish.

## Rolling back

A version marks itself good when it first reaches the main menu, whatever
is open over it: the welcome, a message or Settings. Until then, a start
that does not get there counts as failed only when it crashed or stopped
with an error. A start you quit before the main menu takes its count back,
and how long a start takes to load never counts. On macOS and Windows the
game counts a start before it loads the game's files or a mod, and after
two failed starts it hands the kept version to `oa-update` and leaves. On
Linux and Steam Deck the launcher counts in `<install>/update-starts` and,
at the same point, points `current` at the kept version and starts it; a
quit takes one off that count. A run that only checks something, and a run
you asked to leave unattended, is not counted as a start. A version that
already reached the main menu is not put back by this.

The helper watches the first start it makes of the new version. A start
that reaches the main menu ends the watch. One you quit before the main
menu ends it too, and nothing is started again. A start that crashed is
started once more, and a second crash puts the kept version back. A start
the helper cannot see is never taken for a failed one.

The kept version comes back with the preferences file copied when the new
version was swapped in. It remembers which game you were playing when you
went back, even if you switched games after the update. Confirming a roll
back cancels an installation scheduled for that quit. A run without a
preferences file cannot install or roll back a release.

The bad release is not offered again. Saves, mods,
the user folder and installed content stay where they are. The old version
says "Back on {version}", with SHOW THE LOG and OK.

Settings › Updates shows Previous version when a profile and a kept version are available, and
**Roll back…** asks once, then restores the same way. The question, "Roll
back to {version}?", shows what comes back (Open Annihilation {version}
and your settings from before you updated) beside what stays as it is
(saved games and replays; mods, maps and key layouts), warns that
settings you changed after updating are replaced by the ones you had
then, and says the game closes, puts the kept version back and starts
again, and that the version you leave is not offered again until a newer
release. **Cancel** is marked, so Enter does not roll back; **Roll back
and restart** does. A roll back that fails undoes what it had done and
says "The roll back failed. Nothing was changed.", or, when that undo does
not finish, "The roll back failed. The game could not be put back."

## Turning it off

On the welcome's online step, changing to **Not now** sets Check for updates
to Never, and changing to **Turn on online features** sets it to
Automatically. **Next** on the answer the step opened on leaves it as it is.
Settings › Updates sets the same choice, and it takes effect when you press OK.
Never makes no request. The setting is `open-annihilation.update-check` in
the [preferences](../src/platform/preferences/README.md).

## What happens when you update

When a verified package is scheduled for the quit and you quit, or you
choose to install it now, the game writes a plan and starts `oa-update`,
then quits. The helper waits until the game has left, and until every other
program started from the same folder has closed: another copy of the game,
which a script may have started beside it, or one of its tools. While one is
open the window says "Close the other Open Annihilation windows." If one is
still open after a minute, nothing is changed, the version you had is not
started again, since it is still open, and the next start shows that the
update was not installed, with **Try again**. The helper then
checks the saved feed's signature against the keys this build pins, that
the feed names the channel the game fetched it for, and the downloaded
package's name, size and SHA-256 against that feed. A
package that does not match is not unpacked. The window says "The update
could not be checked. Nothing was changed." and the game starts again on
the version you had.

While the helper works it can show a small window, the same kind the game
shows for a long task, drawn with the fonts the game ships. The title and
the line are already in your language, for example "Installing 0.8.7" and
"0.8.6 is kept, in case you want it back. The game starts again by
itself." A swap that finishes quickly shows no window.

The version you had is kept, and a copy of the preferences file sits in
`updates/previous`. `updates/state.json` records what is installed and what
was kept. On Windows, an installed copy keeps the program files in
`updates/previous` and then runs the new setup, from a copy of the helper
in the updates folder so that the setup replaces the helper too. The setup
also moves aside a helper still running from the game's folder, so a copy
whose helper is older than this is given the new helper by its next update. If you decline the
permission prompt, nothing changes and the game says "The update was
cancelled." If the setup fails, the helper puts those files back; where
your account cannot change the game's folder, as in Program Files, Windows
asks for permission for that too. If you decline it, the files stay
half-moved, the game says recovery did not finish, and the next update
asks again before it does anything else. A zip copy keeps the program files in `previous` beside the
game. On Windows 95, 98 and Me the window says "Restart Windows to finish
installing {version}." and the game waits for that restart. On the other
systems the game starts again. If a step fails after the helper has
changed the game, it puts back what it had changed and the window says
"The update failed. The game was put back." The game starts again on the
version you had. The helper makes no request of its own.

On a Mac, the helper checks that the new app is signed by the same team,
that the signature is valid, and that Apple has notarized it. It then moves
the app you were running aside and puts the new one in its place, and
starts it the way the Finder does, so the game keeps its access to your
Documents folder. The zip in the top folder the release names,
`open-annihilation-v0.8.8-macos-universal` for 0.8.8, is the one it
unpacks.

When you cannot move the app yourself, as when the installer package put
it in Applications for the administrator, or your account cannot change
Applications, the window says "Only an administrator can replace this
copy, so macOS asks for an administrator's password." and macOS shows its
own prompt, which names the version and the folder. Only the two moves run
with the administrator's rights: everything the helper writes in your
Library, the receipt, the log, the copy of your preferences and the record
of what was kept, stays yours, and the game never starts with those rights.
The new app takes the owner the old one had, and the kept app becomes
yours. Every account on the Mac can read and start the new app, as the
installer package leaves it, and nothing in it can be changed by another
account. If you close the prompt, nothing changes, the version you had starts
again and says "The update was cancelled.", with **Try again**. Rolling
back such a copy asks the same way.

Before the update counts as installed, the helper checks that your account
can open the new app: read its `Info.plist` and start the game and the
helper inside it. If it cannot, or one of them is missing, the helper puts
the version you had back, the log names the file, the game starts again on
that version and says "The update failed. {version} was put back.", and the
receipt's step says "the player's account could not start the version put
in place".

A copy macOS is running from a protected place asks you to move it to
Applications first, and is not replaced where it stands.

## Linux and Steam Deck

A Linux or Steam Deck copy in a folder you own updates in that folder. The
first update moves the program into `versions/<old>/`, puts the new release
in `versions/<new>/`, and points `current` at the old one until the next
start. A launcher takes the place of `open-annihilation`, so a Steam
shortcut or a desktop entry that names that file keeps working. It does not
name a folder inside `versions/`. The next start makes `current` name the
new version and starts it. The launcher deletes nothing. A later update
removes a version that is neither the one running nor the new one.

On a desktop the helper starts that launcher at once. On a Steam Deck it
does not start the game. The window says "{version} installs the next time
you start Open Annihilation."

A copy under `/opt`, `/usr`, `/snap` or `/var/lib/flatpak`, a copy you do
not own, and an AppImage or Flatpak only shows "This copy is installed for
the whole system, so it cannot replace itself. Install the new release the
way this copy was installed."

An install of 0.8.6 or older is still updated by hand once, to 0.8.7.
After that the game updates itself. `oa-tool` is `current/oa-tool` once
the first update has made `current`.

## Copies a package manager updates

A copy from Flathub, Nix, Homebrew or a distribution is built so it does
not replace itself. It still checks for a release when you allow it. The
prompt says who updates it, for example "This copy came from Flathub,
which updates it." and "Open your software centre, or run:" with the
command on the next line. There is no Skip, Later or Download update. OK
dismisses it until the next start. Settings › Updates keeps Check now, and
the card says "Updated by Flathub". The command is shown as it was
written.

The repository's Nix package for Linux is built this way. The official
Windows package still replaces itself.

iOS is built the same way and names nobody. The notice says this copy
cannot replace itself and offers the release's page beside OK. You build
the new release the same way
([iOS](installation/ios.md)).

A packager sets this in
[What a platform can do](development/platform.md#what-a-platform-can-do).
