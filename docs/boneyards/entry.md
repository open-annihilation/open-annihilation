# Entering the Boneyards

Total Annihilation's **ENTER** and Kingdoms' **War Room** check the online
features, game files, Open Annihilation release, mod and Boneyards package
in that order. The games share the decisions and the update service.

## Kingdoms

Choose multiplayer, then the War Room. The connection question still
comes first. Cancel a check or decline a question to stay at the connection
list. **Turn on** enables the disabled update and content checks. Kingdoms
then checks the archives in the selected game folder against the known
game files. The game goes on while it reads them, and **Cancel** stops the
check. The Iron Plague counts when present. Music does not. A missing,
changed or extra archive stops entry before the release check. The message
names the file and folder. **Repair…** opens Settings at Game Content.
Copy the game again from your installation or CD to replace changed files.

If the release check fails or takes half a minute, **Try again** asks
again. A newer release offers **Update** or **Cancel**. The game stays
out until it is up to date. A release installed by the updater resumes
entry on the next start. A release offered on its web page needs a manual
install. A mod selected in Settings offers **Switch off and enter**.
The game remembers the mod, restarts without it and resumes entry once.
On leaving, **Switch on** restarts with that mod and **Not now** leaves it
off. Either answer clears the reminder. A mod specified at launch requires
starting again without the mod option.

The last check asks the catalogues for the War Room's own package, id
`kingdoms-boneyards`. With none listed the entry goes on, as the console is
part of the game. A listed one is downloaded and installed once, under
`Expansions/kingdoms/kingdoms-boneyards/`, and again when the catalogue
lists another. It brings the list of servers offered at login. Files the game wrote there are kept. A download that fails
or is cancelled leaves the player at the connection list and the installed
copy as it was. A registry that needs an install ID asks first. Total
Annihilation's package is a different one, and neither game downloads the
other's. Settings › Game Content does not list the War Room's package.

The update console lists the game's archives as the bar fills, then gives
way to login. Headless and unattended runs, game checks and Boneyards
recordings skip the questions and leave the player's settings and pending
visit alone. An unattended run still fetches a listed package. Headless
runs, checks and recordings ask only the registries the player added, never
one that ships with the game.

### Battles that count

The War Room launches and reports battles only on plain Kingdoms, with or
without The Iron Plague. A battle hosted or joined there is refused, with
the reason in the War Room, when:

- a mod is on: "Switch your mod off. The War Room launches and reports
  battles only on Kingdoms and The Iron Plague.";
- a mutator is on: "The Boneyards launches and reports games only without
  mutators. Turn the mutators off to play in the Boneyards.";
- Developer Mode changes the simulation: "Developer Mode changes the rules
  of this battle. Turn Developer Mode off in Settings › Developer." Developer
  Mode with no such change is allowed;
- Enhanced Mode is on: "Turn Enhanced Mode off to play in the War Room.";
- an archive is missing, changed or not the game's own: "Ridge.ufo in … is
  not one of Kingdoms' own files. Leave the War Room and repair it in
  Settings › Game Content."

When the files or the rules cannot be read, it says "The War Room could not
check the game files and rules."

The same rules are checked again as the battle begins, on each player's
machine. The reports of its scores are judged on the rules the battle began
with, so a setting changed while it is played counts from the next battle.
The files are checked again before each report. After a refusal the service
is told that the player has left the battle and nothing more is reported,
also when the cause is mended. A battle already being played goes on.

In the online battle room the host's Play is refused while any player's
files differ, the host's own included. The chat names that player once:
"Kestrel's game files differ from Kingdoms'; they must repair them before
this battle can start." That player reads "Your game files differ from
Kingdoms', so this battle cannot start. Leave it and repair them in
Settings." Once the files match, Play works again.

## Total Annihilation

The main menu always shows a way into the Boneyards. It looks the same
whether or not the Boneyards expansion is installed. While `by.ccx` is not
mounted, the Boneyards' art is drawn from the graphic embedded in the game.
Once that archive is mounted, it is drawn from the archive, and the picture
is the same.

### The strip and the ENTER plate

The way in takes one of two forms, chosen once a run, as the main menu's
picture is first loaded:

- **The strip** is the Boneyards' 640 by 102 panel across the bottom of the
  menu, from row 378: the status line, Single, Multi, Intro and Exit, the
  credits spot, the red ENTER button and the row of activity lights. It is
  drawn where the menu's art in those rows is the base game's: on plain
  3.1c, and on the mods drawn on its art.
- **The ENTER plate** stands in for the strip on a menu whose art is a
  mod's own. The menu keeps the MAINMENU.GUI it has without the Boneyards,
  the mod's own or the base game's, also when the Boneyards expansion is
  installed (only the played mod's own folder counts as the mod's), so
  every one of the mod's buttons is where the mod put it and works as it
  does without the Boneyards. The plate is the strip's own riveted ENTER
  panel, 135 by 66 pixels from (253,380) of the strip: its screws, the
  Boneyards and ONLINE GAMING lettering, the red ENTER and the eight
  lamps. The strip draws it, in the base game's palette, and it is copied
  at its own size inside a one-pixel dark line, with no frame of Open
  Annihilation's. Its ENTER presses and lights as on the strip; the rest
  of the plate takes no click. While a connection is still closing, ENTER
  is greyed and the lamps run, as they do on the strip. Nothing else of
  the strip is drawn or takes the pointer, and with no palette nothing
  is.

The game sets the menu's FrontendX against the base game's over the
strip's rows. When at most a tenth of those pixels differ (any channel by
more than 24), the strip is drawn; otherwise the plate (button mode). The menus drawn on
the base game's art differ by 4% at most, a recoloured copy among them, and
the menus with art of their own by 17% or more. The log says which form was
chosen and the share, for example `boneyards menu: button mode; the menu's
art differs from the base game's in 66.1% of the strip's rows`. Forcing the
strip with `mode: strip` on art of the mod's own draws it through that
art's palette, so its colours come out wrong unless the palette is the base
game's; the plate is always drawn in the base game's palette.

While the strip is drawn, it takes every pointer event inside its own rows,
so a button of the menu under its art takes no click. Credits, under the
strip's credits spot, still opens the credits. In button mode the plate
takes a click on its own art only. A click under the plate reaches the
menu, and the order's Credits stop is the menu's own Credits, ringed where
that control is drawn. A press that began above the
strip keeps its release wherever it lands. A gadget only partly under the
strip keeps its visible part. A gadget wholly under it takes no keyboard
focus and no quick key, unless it is one of the menu's own SINGLE, MULTI,
INTRO, EXIT or Credits, which the strip's own buttons show: their keys do
what the strip's buttons do.

Open Annihilation's two buttons stay where 0.8.14 put them: at the top
right while the strip is drawn, clear of it, and at the bottom right on
every other menu. Nothing moves them.

The plate stands where the mod's profile puts it, or else at the default
place, the top right 8 pixels in: (497,8). The game does not look for a
place clear of the menu's buttons or of the words painted into its
picture; each mod's profile names the place that suits its menu. The log
says where the plate stands, for example `boneyards menu: the ENTER plate
stands at 497,8, the default place at the top right` or `... at 172,377,
where the mod's profile puts it (media.boneyards-entry)`, and adds a line
when the plate covers a gadget of the menu or one of Open Annihilation's
buttons.

A mod chooses for itself in its `oamod.yaml`, under `media`, with
`boneyards-entry`:

- `mode` is `auto` (the measure above), `strip`, `button` or `none`.
  `none` shows neither the strip nor the plate, and the menu keeps its
  layout without the Boneyards as in `button`; the B key and `-y` still
  enter.
- `x` and `y` are the plate's top-left corner in the 640 by 480 menu's
  pixels, given together: `x` from 0 to 505 and `y` from 0 to 414, so the
  whole plate stays on the menu. They place the plate in button mode only;
  in strip mode the log says `boneyards menu: media.boneyards-entry x X and
  y Y place the ENTER plate in button mode only; this menu is in strip
  mode`.

The mode alone:

```yaml
media:
  boneyards-entry: {mode: button}
```

The place alone, with the mode chosen from the art:

```yaml
media:
  boneyards-entry: {x: 8, y: 8}
```

Both, World Domination's plate between its EXIT and SINGLE:

```yaml
media:
  boneyards-entry: {mode: button, x: 172, y: 377}
```

`boneyards-entry` is a mapping: `boneyards-entry: button` is refused with
`media.boneyards-entry: must be a mapping of mode, x, y`, and `x` without
`y`, or `y` without `x`, with `media.boneyards-entry: x and y must be
given together`.

Leaving the key out is `{mode: auto, x: 497, y: 8}`. The key is a view
key: it never reaches the rules every machine of a battle shares (the
profile's sim hash). An engine older than 0.9.0 refuses a profile with it
as an unknown key, so a mod that uses it requires `>= 0.9.0`
([docs/mods/oamod-standard.md](../mods/oamod-standard.md)).

`native-boneyards-menu-modes` checks both forms with made-up mods, played
with the Boneyards installed as the expansion: one drawn on the base
game's art, whose own EXIT lies under the strip's art and whose profile's
place is logged as unused; one with art of its own and no MAINMENU.GUI,
which keeps the base game's SINGLE at 139,393 and opens the Boneyards from
the plate's ENTER at the default place; and the same with the place
40,200 in its profile. Its lines are `boneyards menu modes check: strip:
...` and `boneyards menu modes check: button: ...`.

### What ENTER does

ENTER, on the strip or the plate, the B key and starting with `-y` do not
open the Boneyards at once. The game first makes sure of five things, in
this order, and only then shows the update screen and opens the
Boneyards. A player never lands in a half-installed or out-of-date
Boneyards.

Whenever it asks nothing, a line says what it does, from the press to the
update screen: "Checking Total Annihilation's files…", "Checking for a
newer Open Annihilation…", "Checking for a newer Boneyards…", "Fetching
the Boneyards… {percent}%", and "Starting again to enter the Boneyards…"
when the package it installed is put in use by a restart. The run after
that restart shows the lines from its first picture. **Cancel** on a check's
line stays on the main menu. The check of the files can hold the picture
for some seconds, so it starts only once the frame with its line is shown.
The questions and the lines are written in the size and the type of the
Library's questions. A run nobody watches shows none of the lines.

1. **The online features.** The Boneyards needs the check for updates, the
   check for content updates, and, when the registry the package will come
   from requires one, that registry's install ID. When any of those is
   off, the game asks. Either check being off names both checks, as 0.9.0
   did: "The Boneyards needs Open Annihilation's online features: update
   checks and the content catalogue. Turn them on and continue?" When the
   game already has that registry's list, from this start or an earlier
   one, one question names the checks and the install ID together: "The
   Boneyards needs Open Annihilation's online features: update checks, the
   content catalogue and {registry}'s install ID. Turn them on and
   continue?" The install ID on its own is "The Boneyards needs
   {registry}'s install ID turned on. Turn it on and continue?"
   `{registry}` is the registry's name, Core Prime for the one the game
   ships. A player with a check off and no list kept sees the checks
   question first, then the install-ID question. **Turn on** sets each
   check that is off to Automatically, and, when the question named an
   install ID, clears that registry's off choice. When the question comes
   as you press ENTER, Turn on goes on to the update check first. A
   question asked once the catalogue has answered, such as the install-ID
   question after the checks question, goes straight to the fetch, which
   makes the install ID. **Cancel** stays on the main menu and changes
   nothing. A registry that does not require an install ID is never asked
   about one, even when its key is off. A player who went offline at first
   run has both checks off and Core Prime's install ID off. When the game
   already has Core Prime's list, from this start or an earlier one, that
   player sees the one question that names the checks and Core Prime's
   install ID. With no list kept, that player sees the checks question
   first, then the install-ID question.
   [What entering the Boneyards turns on](../settings.md#what-entering-the-boneyards-turns-on)
   names these settings.
2. **Total Annihilation's own files** ([below](#the-game-files)).
3. **The latest Open Annihilation.** The game asks the update feed for the
   player's channel and waits for its answer; it does not go on without
   one.
   - When a newer release is out, it asks "Open Annihilation {version} is
     out. The Boneyards needs the latest version." with **Update** and
     **Cancel**. There is no Not now: the Boneyards is never entered on an
     older Open Annihilation. **Update** downloads the release the way
     Settings › Updates does, shows its progress (Cancel stops the
     download), and once it is ready installs it and starts the game
     again. The new run goes straight into the entry, as after a mod is
     switched off. Where the release is offered only on its page, to be
     installed by hand, **Update** opens that page and the entry stops.
   - When the check fails, offline or with the feed out of reach, or does
     not answer within half a minute, the game says "Open Annihilation
     could not check for updates." with **Try again**, which asks the feed
     again and waits, and **Cancel**.
4. **The mod**, when one is on (below).
5. **The latest Boneyards.** The game asks each catalogue once more for its
   current list and waits for the answer. The expansion's `.oa-content`
   record names the package it was installed from, the whole `.oaexp`'s
   SHA-256 and its release. The package is downloaded and installed only
   when the catalogue's current package is another, when the expansion is
   not installed, or when its record names no package (a copy a 0.9
   development build installed, which is then fetched once and recorded).
   When the record names the catalogue's package, nothing is downloaded or
   installed. "Fetching the Boneyards… 42%" shows on the menu while a
   download runs, and a click then does nothing. A copy no catalogue lists
   is used as it is. A game folder that holds the Boneyards' files itself,
   as a 1998 Boneyards install does, holds the bytes every package of the
   expansion carries: nothing is fetched then, and no catalogue is asked.

   A package the entry installs, a first install or an update, is put in
   use by starting the game again once. The Boneyards' screens are built
   with the main menu, before the package was there, so the game turns the
   expansion on and starts again, and the new run mounts the package from
   its start and enters on its own. The Boneyards never open without their
   art. A run that was itself started again to enter, and still finds a
   package to install, stops with "The Boneyards is installed. Start Open
   Annihilation again to enter the Boneyards." instead of starting again.

   An install over a copy already there replaces its files where they are:
   a file that already holds the package's bytes is left alone, the
   folders stay, and files the game wrote beside the package's own, such
   as `Boneyards/<area>_map.gwm` or the Boneyards' saved files, are kept.
   No second copy of a folder is left behind, and an empty numbered copy a
   file sync made of one of the package's folders ("Boneyards 2") is
   removed.

Then the update screen, the 1998 one with its "Verifying …" lines, shows
what was checked: the online features, the game files, Open Annihilation
up to date, and the Boneyards expansion up to date or just installed. It
is a short look, and the Boneyards open.

A catalogue with no such package, a download that fails, or a check the
server asked for that the game cannot do, shows the Library's own message
and stays on the main menu. **OK** closes that message. Clicking ENTER
again starts over.

A run with nobody to answer is quiet: `-y`, a headless or unattended run,
and the game's checks. It is asked nothing about the online features or
an update and changes no setting. Its log says what a player would have
been asked, as `open-annihilation: entry: a player would be asked: ...`,
and it goes on as such a run always has: `-y` stops when both checks are
off and does not wait for an update check that has not answered, and a
newer release is not taken. When a needed install ID is off, the same log
line names that question, the off choice is left as it was, and the
download then stops with "Downloads are off for {registry}.", for example
"Downloads are off for Core Prime." Every stop is also logged as
`open-annihilation: entry: stopped: ...`. The run still brings the
Boneyards package up to date when the install ID is not off, and no
question ever holds it: like a player's entry it asks every registry, the
built-in one included, for its current list, and replaces a missing,
unrecorded or changed copy from it. A machine nobody watches, such as a
test machine playing on a live server, so takes a newly published
Boneyards package on its own.

The game's own checks are the exception. A `--headless-check` run, or a
run with one of the Boneyards' check options (`--check-boneyards-*`,
`--enter-boneyards`, `--check-strip-buttons`, or a `--boneyards-replay` of
recorded replies), asks only the registries the player added, never a
built-in one, and never takes the package from a built-in registry,
whatever the copy's state: a copy installed is used as it is, and a missing
copy that no added registry lists stops with the catalogue's message. It
starts no update check of its own either, unless it named a feed
(`--update-feed`), as the checks do with a feed on the same machine. A
check never contacts a live server.

### The game files

The Boneyards plays only Total Annihilation's own files, and refuses the
others outright. Entering is refused while a file of the base game, or of
an expansion that changes the rules, is not a copy the game knows, or while
a stray archive lies in one of those bundles' folders
([Game content](../game-content.md#only-the-bundles-own-archives)). Music
changes no rules and is not counted. The Boneyards expansion's own files
are left to its update below, but a stray archive in its folder counts. The
question names the file and its folder:

- a stray archive: "rev31.gp3 in …/Expansions/totala/battle-tactics is not
  one of Total Annihilation's files, so the Boneyards cannot be entered.
  Remove it to enter.";
- a file that is not a known copy: "totala1.hpi in …/Games/totala does not
  match Total Annihilation's, so the Boneyards cannot be entered. Copy the
  game again from your own install or CD to enter.";
- a game folder that is not Open Annihilation's own copy, checked as the
  player enters by the bundle hashes: "Cometctr.ufo in … is not one of Total
  Annihilation's files. The Boneyards plays only Open Annihilation's own
  copy of the game: copy it from your own install or CD to enter."

**Repair…** stays on the main menu and opens Settings at Game Content,
where the stray archive has its **Remove…** and **Copy again from…** copies
the game from the player's own install or CD
([Settings](../settings.md#game-content)). Retail files are never
downloaded. **Cancel** stays on the main menu. Once the files match,
ENTER goes in.

`-y`, and a run with nobody to answer, asks nothing: Open Annihilation's
own copy with such a file stops the entry with the same sentence in the log
(`open-annihilation: entry: stopped: ...`). A game folder that is not that
copy is not checked on such a run, nor by the game's own checks
(`--headless-check` and the Boneyards' check options), which play an
install as it is.

`native-boneyards-entry-files` enters as a player, over a game folder that
is not the copy and holds archives no bundle lists. The entry stops before
anything is fetched, the question names the first such archive, and Repair…
opens Settings at Game Content. Its line is `boneyards entry check: files:
Cometctr.ufo refused the entry, the question named it, and Repair opened
Game Content`. The other entry checks link their game folder without such
archives.

A battle the Boneyards launches, from the Main Frame, QuickPlay or the
Locator, is refused the same way, as the mod is: the console's message names
the file, "rev31.gp3 in … is not Total Annihilation's own. The Boneyards
launches and reports games only on Total Annihilation's own files. Leave the
Boneyards and repair it in Settings › Game Content.", and the client leaves
that battle. A game is not reported on such files either. In the battle room
of a Boneyards battle, **START** is refused while any player's presence says
their files differ, and the room names that player
([Content in the battle room](../multiplayer/content.md#battles-that-count-for-a-ladder)).

### The mod

When a mod is on, other than the Boneyards' own files, the game asks: "The
Boneyards plays Total Annihilation without mods. Switch {mod} off and
enter the Boneyards?" **Switch off and enter** switches that mod off and
the game starts again. The next run goes straight into the entry, the way
`-y` does, and it does not end the run when the player leaves. **Cancel**
stays on the main menu with the mod still on. The mod that was switched
off is remembered.

When the player leaves the Boneyards and comes back to the main menu, the
game asks once: "Switch {mod} back on?" **Switch on** switches it back on
and the game starts again. **Not now** leaves it off. Either answer forgets
the remembered mod. The same question is asked once on a later ordinary
visit to the main menu when a remembered mod was left behind. It is not
asked on the run that is about to enter from the switch, and it is not
asked for `-y` or for a run with nobody to answer. `-y`, and a run with
nobody to answer, switch a stored mod off without asking and say so in the
log. That quiet switch does not save a one-shot request, because the run
enters again on its own. The request the **Switch off and enter** button,
or **Update**, saves is cleared when the entry begins, so the ordinary start
after that does not enter by itself. Plain 3.1c, Core Contingency, Battle
Tactics and the Boneyards' own files are not a mod, so they are not asked
about.

A mod named on the command line is not switched off. That is `--mod-dir`,
`--mod`, or a launch file's `content.mod`. Since the entry cannot go on,
this is said first, before anything is asked or changed: the player reads
"Start Open Annihilation without the mod on its command line to enter the
Boneyards." on one button and stays on the main menu. `-y` and a headless
run log that sentence and do not start again. The stored Mod setting is
left as it is.

Developer Mode on plain 3.1c, Core Contingency or Battle Tactics is not a
mod, so the game folder is not switched off to enter. A battle is still
refused when Developer Mode has changed the simulation.

Switching away after LOGIN, or while a login started with `-y` is still
connecting, does not drop the connection. Once the session is up it stays
up while the window is away. A battle played alone still pauses while the
window is away.

`native-boneyards-login-inactive` replays a login while the window stays
inactive. ENTER BONEYARDS opens the Boneyards, the guest name is filled and
LOGIN is clicked, and the login finishes before the loop is allowed to wait.
Its lines are `the Boneyards opened while the window was inactive`, `LOGIN
acted on while the window was inactive` and `logged in while the window was
inactive`.

A battle launched from the Boneyards starts with no mutators and a locked
picker, whether or not that launch locked the room's other options. The
Mutators button stays locked.
The set remembered for other battle rooms is not applied. Picks for a
skirmish and a campaign stay as they are.

A launch on any other mod is refused. The message says the Boneyards
launches and reports games only on 3.1c, Core Contingency and Battle
Tactics, then "Switch your mod off to play in the Boneyards." A launch with
a mutator on is refused with a message that says to turn the mutators off,
and one with a Developer Mode change to the simulation with a message that
says to turn Developer Mode off in Settings › Developer. The client leaves
that battle.

A battle room the Boneyards launches opens with Enhanced Mode Off, so the
launch is judged on the rules without it: the Enhanced Mode the menu chose
does not refuse it. A game reported while it plays Enhanced Mode outside
such a launch is refused with a message that says so.

`native-boneyards-mod-entry` plays this offline. It switches made-up mod
Ridge on, asks, answers **Switch off and enter**, and finds the next run
with no mod and the entry under way. It passes twice in a row. Each run
leaves no pending entry, no remembered mod and no mod selected.

`native-boneyards-entry-install` and `native-boneyards-entry-update` enter
as quiet runs over a registry on the same machine that lists the Boneyards
as the catalogue does: one `.oaexp` holding the archive beside the
Boneyards folder, built at run time from the installed game, over a game
folder that holds neither. `install` turns both online checks off: the run
is asked nothing, changes neither setting, fetches the package once,
records it, and opens the Boneyards with an image of the expansion
folder, the console's art from its archive and the message chime as that
archive holds it, with no sound missing. `update` is offered a newer game
and goes on without it; a second entry over the recorded package
downloads nothing, a changed catalogue package is fetched and installed
once over the copy in place, keeping a war map written into its Boneyards
folder and leaving no numbered copy of it, and a fourth entry downloads
nothing again. `boneyards-entry-flow` checks the decisions before the
package: the online features, Update and Cancel, the carried request, the
page-only release, Try again and the quiet runs; and which registries a
check that faces a player, a headless check, `-y`, a player's entry and a
run that plays unwatched reach, with the package each then takes.

The login console opens with Registered User chosen and the password field
shown. Guest Login is drawn grey and cannot be chosen. LOGIN stays grey
until a name and a password are filled. Clicking LOGIN, once it is lit, or
pressing Enter in the password field, starts the login. A click while
LOGIN is grey does nothing.

A grey control says why. Pointing at Guest Login, or pressing it, adds "No
guests. REGISTER makes an account." to the Status list; LOGIN, and Enter in
a field while the other is empty, add "Type a username and a password to log
in." One such line ends the list at a time, and what the session reports
stays above it. In TA: Kingdoms the console's help line says the same for
Guest Login, its words and the grey sword: "No guests. Register makes an
account.", "Type your username and password", and "Signing in..." while a
login is on its way.
