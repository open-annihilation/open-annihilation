# The welcome setup

A start that does not already have the game copied, and that did not name
a folder, walks five steps before the menu: the language, where the game
is, the copy and its check, online features, and the two buttons. The
first three are drawn in Open Annihilation's own window, with its bundled
fonts, and the language chosen at the first step is the language the later
steps speak. From the first step to the last the header says Setup and
counts to four, the copy being part of the game step, and the type and the
system's pointer stay the same: the game's own pointer takes over with its
menu. Where **Next** takes no press, a line beside it says what to do. A player who already has the game copied, or who named a
folder with `--game-dir`, sees only the welcome: the language, online
features, and the two buttons, over the main menu, as 1 of 3, 2 of 3 and
3 of 3. Total Annihilation: Kingdoms shows the last two of them over its
own main menu ([in Kingdoms](#in-kingdoms)).

The first start of all, when neither Total Annihilation nor Total
Annihilation: Kingdoms nor a demo of either is found and `--game` names
none, asks about both on the game step ([the first start](#the-first-start)).
The Library's **Install** walks the game step alone for one more game
([Install in the Library](#install-in-the-library)).

The left footer button says the same word on every step of one walk.
A first start, when nothing is set up yet, says **Quit**. **Quit** leaves
without writing `open-annihilation.first-run` and without leaving a copy
running. Closing the window does the same, so the next start shows the
walk again. The Library's **Install** says **Cancel**, back to the game
that is running. A re-run (Settings › System › Welcome setup, **SHOW AGAIN**)
and the welcome a player who already has the game sees say **Skip** on
every step. **Skip**, or **Start playing** at the end, writes
`open-annihilation.first-run` as `done`, and the walk does not return.

The welcome stays hidden in a headless check, a benchmark, a stage run, a
run driven with `--fark`, an unattended run, and a run that names
`--preferences-file`. `--first-run` shows it anyway, including after it is
done. The five-step walk is not shown to a player who already has the
game, and it is not shown when `--game-dir` names a folder. While the
welcome is up, or about to be, the question about a missing language stays
closed, and a language chosen here is not asked about afterwards.

On a phone, the [Game files](game-files.md) screen still brings the files
in. That import is written into the same managed folders, and the staged
folder is removed once the copy finishes, so the game is not kept twice.

## Welcome

![Welcome in a 1280 by 720 window: Welcome at the top left, the title Welcome to Open Annihilation, Choose your language, and a carousel of languages with English in front, Skip, Back and Next at the bottom.](images/first-run/welcome.png)

On the welcome walk the page word is Welcome, the step is WELCOME, and the
count is 1 of 3. The footer is **Skip**, **Back** and **Next**. On the
five-step walk the page word is Setup, the step is LANGUAGE, and the count
is 1 of 4. That footer's left button is **Quit** on a first start and
**Skip** on a re-run, and the same word stays through the game, the copy
and online features. Full screen, the header shows Open Annihilation's
app icon and its name before the page word. In a window, whose title bar
already names the game, the header leaves both out: the page word stands
at its left and the step at its right. Switching between a window and
full screen while the setup is up redraws the header the other way. The
footer buttons are the dialog buttons Settings uses, with the primary
button on the right, and the header and footer sit inside the window. A
footer button is at least as wide as its caption, so **Copy the game**
stays inside the window.

The setup grows with the window. Up to 960 by 540 points it is laid out
in the window's own points, Compact below that. A larger window draws
that same 960 by 540 room larger, so the words, the footer's buttons and
the cards grow together: by four thirds in a 1280 by 720 window, and
twice in a 1920 by 1080 one, whatever the display's pixel density. The
footer's buttons are then at least 69 by 22 and 104 by 34 points, and the
small text 13 and 20 points. That is while the Interface size is Auto; over
the main menu it goes on whole steps when the modern fonts are off. An
Interface size chosen in Settings is kept as it is, in the setup's own
window, in the folder locator it opens and over the main menu alike.

The title is "Welcome to Open Annihilation" and the line under it is
"Choose your language."

The language in use starts in the centre, in front of the cards beside it.
A move eases to the next card over half a second, and the window draws
every frame of that move. The place at a moment depends on how long the
move has been running, not on how many times the window has been drawn.
In a window too low for all of it, such as a phone's, the cards give up
height, so the note under them ends above the footer. At Compact the cards
beside the middle one show their badge and their own name alone.
Cards one or two steps away stay readable. The two furthest from the
centre show no pill, because a pill turned with those cards cannot be
read. The centre card and the card one step to either side keep theirs.
The floor's grid is drawn behind the cards, at half the strength of a
rule, so the lines do not meet the cards as a table.

![The language step of a first start, full screen at 1920 by 1080: the app icon, Open Annihilation and Setup at the top left, English centred and ringed, Active and Built in whole, and a fixture pack offering Get.](images/first-run/language-1920x1080.png)

![The same step in a 1280 by 720 window, with Setup alone at the top left.](images/first-run/language-1280x720.png)

![The same step in a 640 by 480 window.](images/first-run/language-640x480.png)

The card in the middle is the one the step marks: the accent ring once
it faces the player and, while the step speaks its language, the accent
badge and the **Active** pill. The cards are one stop. Tab and
Shift+Tab leave them. The step opens with the keyboard focus on the
middle card, and the first key shows its ring. Left and Right, a controller, the wheel, the arrows and a press
on a side card all move that mark with the carousel, at every moment of
the move. The language
in use loses it while another card is chosen, and its pill then says
**Built in** or **Installed**. While a pack that is not installed is in
the middle, no card says **Active**.

The carousel lists the built-in languages in the order the game keeps them
(English, Deutsch, Español, Français, Italiano), then language packs that
are already installed, then each language pack Core Prime lists when
downloads are on and that catalogue can be read. The pre-game window reads
that catalogue the same way the welcome over the menu does. A pack that is
not installed yet wears **Get** and its size. While a built-in language, or
a pack already installed, sits in the middle, this step speaks that
language before it is chosen: the title,
"Choose your language.", the note and the offline lines under the
carousel, a download's status, the step line, and **Skip** or **Quit**,
**Back** and **Next**. Turning to a language the game cannot read yet
puts those words back in the language in use, and nothing is downloaded
just to preview one. The other two steps stay in the language in use
until the player chooses. **Next** on the language in use keeps the
stored one, such as System default; with none stored, it stores that
language. Choosing a built-in language, or
an installed one the game can show, switches at once and the whole game
is drawn again in that language. The carousel is a ring: left from the
first card goes to the last, and right from the last goes to the first,
one card either way. A single click on a side card brings it to the
centre. A double-click on any card centres it and chooses it. Choosing a
pack downloads it. The card says
"Downloading" and how much of the file has come. **Cancel download** stops
it. The card then says "Checking…", and the pack is installed and switched
to as soon as it is ready. A download that fails says "Couldn't download",
with the reason under the card, and **Retry**. **Next** stays available
either way, and the language stays as it was until a pack is installed.

Under the carousel, a note says that other languages download from Core
Prime. While a language that is not installed is in the middle it adds that
the first download makes a random install ID, which a later step explains.
**Next** is disabled while a download is running, and
the line beside it says "Wait for the language to download, or cancel it."
Escape, and B on a controller, do nothing on this step.

While the list of languages is being read, as on a first start, the line
under the note says "Reading the list of languages…". The packs join the
carousel when it has been read, behind the cards on screen, which keep
their places.

## When the packs cannot be fetched

![The same welcome step with the catalogue unread: the language packs say Offline, and a line says the catalogue could not be read.](images/first-run/welcome-offline.png)

When downloads are off, or the catalogue cannot be read, the packs stay on
the carousel as **Offline** and a line under them says why: "Downloads are
off, so language packs stay offline" or "The catalogue could not be read,
so language packs stay offline." The built-in languages still switch.

## The game

![The game: Locate Total Annihilation Game Files, two installer rows with the fuller one selected, Add another, and Copy the game.](images/first-run/game.png)

![The same step for Kingdoms, from the Library's Install: Locate Total Annihilation: Kingdoms Game Files, the disk image found in Downloads with its seven parts and their sizes, Add another, and Copy the game.](images/first-run/kingdoms-game.png)

This step is on the five-step walk, where it is the second step, and on
the Library's **Install**, where it is the first of two.
Language comes first. A start that will show these steps does not ask for
a folder before them: no system folder dialog, no folder locator, and no
Game files screen.

The page word is Setup, the step is THE GAME, or THE GAMES where both are
offered, and the count is 2 of 4.
The title is "Locate Total Annihilation Game Files". The column is as wide as
Settings. Each row is a place that was found: an installer or an
installation, never a folder of loose files such as Downloads. When a
folder was only searched for installers, those installers are the rows.
The fullest place is selected. A row names the file or the folder. Under it
are what the place is, the path shortened under the home folder and how much
is copied from it, then the parts that place holds, each with its size.
It does not name a part the place lacks. The list is
ready when the step opens. Copying still checks each file as it reads
it. When the rows do not fit above the button under them, they scroll
between the title and it, with a scroll bar at their right. The list
keeps the focused or chosen row in view; the wheel, Page Up, Page Down,
Home and End, or dragging the bar, scroll it, and choosing a row brings
the list back to it. The button is **Choose where to copy from…** while no
place is listed, and **Add another…** once one is. It is centred under the rows, at the footer
buttons' height, as wide as the footer makes a button of the same words,
with the same room either side of them, in every language. It opens the
built-in locator in the window, on every desktop and in Steam's Game Mode.
Its title names the game: "Choose the folder or installer of Total
Annihilation". A folder, a disc, a disk image or an installer can be marked
in it, and it says so when the game cannot be copied from the place chosen.
**Use the system picker…** opens the system's folder dialog from there, which
marks folders only: its title asks for the folder the game or its installer is
in. Game Mode has no such button.
**Copy the game** is available
once a row is chosen. **Back** returns to the language. The left button
is the walk's **Quit** or **Skip**.

A place is a folder, a disk image, an application, a GOG installer, an
installer or a demo installer.

Once there is a place to copy from, the line under the rows says the copies
go to Documents › Open Annihilation. With two games to copy it adds the size
of both together.

Over the rows are the ways to set the game up:

- **Locate…** asks for the folder the game is installed in, and plays it
  from there. The line under the ways names the folder. A folder that does
  not hold the game is refused, and the line says why. Closing the folder
  dialog changes nothing. Where no folder dialog opens, the built-in locator
  opens in the window and takes a folder. The
  located folder is kept, and the setup does not ask again while it is the
  folder in use and still holds the game.
- **Copy from a disc or installer** copies the game into Documents › Open
  Annihilation, and lists the places found, as above, for either game.
  Kingdoms is copied from a folder of the game, on this machine or on a
  disc, from GOG's macOS application or disk image, and from GOG's offline
  installer for Windows.
- **Play the demo** downloads the game's demo. The line under the ways
  shows its size, how far it has come, or why it could not be downloaded.
  The same button then says **Cancel download**, and Escape cancels it too;
  from the Library, Escape is **Cancel**, which also leaves the setup.
  One demo downloads at a time; another waits for it.

![The check over the game step: Check that you're a person, the page's address, the code in large letters, Cancel and Open the check.](images/first-run/person-check.png)

Core Prime may ask for a check that you are a person before it hands out a
demo. The Library's window for it then opens over the step: the page's
address, the code to type there in large letters, **Open the check**, which
opens the page, and **Cancel**, which stops the download, as Escape does.
The window closes by itself once the check is passed, and the download goes
on. A check that ran out offers **Try again**.

A way is marked once it has what it needs: **Locate…** after a folder was
found, the demo after it arrived. **Copy from a disc or installer** is marked
as soon as it is chosen, for its places show under it.

**Next** is available once every game to set up has its folder, its place
to copy from or its demo. It says **Copy the game** while one is to be
copied, and **Copy the games** while both are. Until then the line beside it says what is missing: "Tick a game to
go on.", "Press Locate… to find Total Annihilation.", "Press Choose where
to copy from… to find …", "Press Play the demo to get the demo of …" or "Wait for
the demo of … to download."

### The folder locator

![The built-in locator in a 1280 by 720 window: the places at the left, the folder's rows with the game's folder ringed, what it holds at the right, and Cancel and Use this folder in the footer.](images/folder-chooser/desktop.png)

The built-in locator is drawn as large as the step it opens from, with the
setup's buttons and its accent round the selected row. Every row and button
is still at least 44 of the window's own points high. The folder shown is
named by its whole path.

### The first start

![The game step of a first start: a card for each game, both ticked. Total Annihilation is copied from an installer found in Downloads, and Kingdoms plays from its own folder.](images/first-run/games.png)

The title is "Choose Your Games". Total Annihilation and Total
Annihilation: Kingdoms each have a card with a square box. Ticking one shows
its ways under it, and unticking it leaves the game out. While a game is to
be copied, the button that asks for a place stands at the right of its card. Neither is
ticked to start with, and **Next** waits for one. **Next** then sets up
each ticked game: a located folder is kept, and copies run one after the
other. The language chosen on the first step is kept for both games.

With both games set up, **Choose a game** asks which to play. It has the
setup's look, and its header still says 2 of 4.
With one, that game starts. A game left out can be added from the Library.
Total Annihilation's online features and buttons steps follow over its
main menu, and Kingdoms' over its own, the first time each game reaches it.
**Quit** closes the program with the games not yet set up left for the next
start.

### Install in the Library

Library › Games, the **Locate…** button of a full game that is not
installed, opens the game step over the game that is running, as 1 of 2, with that game
alone and its three ways. A copy is step 2 of 2. The language, online
features and the buttons are not asked again. The left button is
**Cancel** on both steps: it returns to the game that is running, which
has stayed as it was. Once the game is set up, the Library switches to it.

## Copying

![Copying: how much of the whole is copied with one bar, the five parts this source holds, two done and one copying, each with its size and its own bar, and Pause.](images/first-run/copying.png)

![The same step after the check: Total Annihilation is ready, 970 MB copied, Every file was checked, Music's tracks note, and Continue counting down.](images/first-run/check.png)

![Copying Kingdoms from its disk image: the same bars, with its seven parts.](images/first-run/kingdoms-copying.png)

![Kingdoms after the check: every part has its tick and its size.](images/first-run/kingdoms-check.png)

The page word is Setup, the step is COPYING, and the count is still 2 of 4. The
title is "Copying Total Annihilation", or "Copying Total Annihilation:
Kingdoms". Under it, a line says where the
bytes are read from. The column is the game step's, as wide as Settings.

The line over the bar and the bar count the same thing, the bytes copied of
the bytes this copy takes: "94.9 MB of 303 MB · 31%". With two games to copy
the end of that line says which this is, "Game 1 of 2". The line under it
says how long is left. For the first seconds it says "working out the time
left"; then it goes by the speed of the last ten seconds, in minutes, and
under a minute it says "a few seconds left".

While the place opens, before the first byte, the line says "Opening" and
its name, and a part of the bar moves along it. After the copy the files are
checked: the line says "Checking the files…" with how far that is, and the
bar fills again with it. Then the title says that the game is ready, the
line says how much was copied, and the one under the bar that every file was
checked, and which game is next when there is one.

The parts the place holds sit in a panel under the bar, each with its size
and a bar of its own that fills over that size. A part the place does not
hold is not listed. Every line of the step has its place from the first
moment to the last, and is left empty while it has nothing to say, so
nothing moves while a game is copied.

After the check a part says only what is not a plain match, such as "17 of 18
tracks". A track the music
bundle never held is a note, and is not a failure. So is a movie the
source holds at another size than Total Annihilation 3.1c's: it is left
out, the game plays without it, and the line names it with both sizes,
such as "Data/2.zrb left out: 41000000 bytes, not 41229000". While the copy runs
the footer's right-hand button is **Pause**, drawn plain. Once the check
is done it is **Continue**, in the accent, and counts down. Before the copy
runs, and while a finished copy is checked, the button takes no press and
the line beside it says which it is.

The panel ends above two centred lines at the foot of the page, "If OA
stops, the copy carries on from here next time." and "To Games and Expansions
in Documents › Open Annihilation", which keep their places at every
window size. The first goes once the copy has ended. When the parts do not
fit, they scroll inside the panel by whole rows, with a scroll bar at its right. The panel follows the bundle being copied;
after the check it shows the first bundle that differs, else the first
with a note. The wheel, the Up and Down arrows, Page Up, Page Down, Home
and End, or dragging the list or its bar, scroll it, and it stays where
the player leaves it until the step opens again.
**Pause** holds the copy, and **Continue** lets it go on. The left button
is still the walk's **Quit** or **Skip**: it stops the copy and leaves.
Escape returns to the game step.

When the copy and the check finish with every taken file matching,
**Continue** shows a countdown of about three seconds, then goes on to
online features. A key, a pointer press, the wheel or a gamepad stops the
countdown. Moving the pointer does not. When the check finds a difference,
the rows say so and **Continue** waits for a press. **Quit** or **Skip**
is still there.

![The copying step stopped before it began: a question over it says Your Total Annihilation has been changed, names rev31.gp3 from Total Annihilation 3.1c and ccdata.ccx from Core Contingency with their sizes there and the sizes they should be, and offers Choose another place and Quit.](images/first-run/changed.png)

When the place chosen holds an archive at another size than Total
Annihilation 3.1c's, as a mod or another program leaves it, the copy
stops before it begins and nothing is copied. That is one of the base
game's archives (`rev31.gp3`, `totala1.hpi`, `totala2.hpi`, or the demo's
`TADemo.hpi`), or an archive of an expansion the place holds, such as
Core Contingency's `ccdata.ccx` or Battle Tactics' `tactics1.hpi`. An
expansion the place holds none of is simply not there, and stops nothing.
A question over the step, "Your Total Annihilation has been changed",
names each such archive in one list, with the base game or the expansion
it is from, its size there and the size it should be, and says that Open
Annihilation needs a fresh Total Annihilation install, without mods, to
set up its copy. Past six archives it names five and counts the rest,
which the game's log names. **Choose another place**, in the accent and
marked, returns to the game step, and so does Escape. Beside it is the
walk's **Quit** or **Skip**. While the question shows, only its buttons
take the keys and the pointer.

A copy that stopped part way opens this setup again at the next start, and
a copy from the same place goes on from the files already copied. The
setup does not open once the base game's
copy names every one of its files. A start that then cannot play the copy
says why and stops ([a copy that does not finish](troubleshooting.md#the-copy-of-the-game-does-not-finish)).

A copy that cannot be made says why under the bar, in the language in use, and the right-hand
button is **Choose another place**, which returns to the game step.

### Copying Kingdoms

Kingdoms' parts are the base game, Iron Plague, the Boneyards and the Darien
Crusades, the movies, the music, extra maps and the Atlas of Darien. All that
the place holds are copied, into Documents › Open Annihilation › Kingdoms,
where Kingdoms also keeps its saved games; those stay as they are. The
players and saved games of a folder's `SavedGames` come along, and the campaign
goes on at the chapter each player has reached. A file of the same name that is
already in the player's folder is kept, and the source's is not copied. Windows
programs, help files and uninstallers are left out. The files are gathered in
`Kingdoms.incoming` beside that folder and moved into it once they are all
there. A copy that is cancelled removes them. One that failed leaves them for
another try in the same setup, and one whose game was closed or crashed for the
setup of the next start, which goes on from them. A setup that ends without the
copy, or a start that plays a game, removes them. When the check after the copy is
cancelled, **Copy the game** checks the files that are in place and copies
nothing again.

GOG's disk image, application and installer are first checked to be the
release Open Annihilation knows. The check then reads every copied file back.
A file differs when its bytes are not the source's, or when it has the name of
one of Kingdoms' own files and other bytes, as a mod leaves it. A place that
holds an archive of Kingdoms or The Iron Plague at another size copies nothing:
the same question as for Total Annihilation, "Your Kingdoms has been changed",
names each such archive.

Every start that plays the copy checks it
([game content](game-content.md#only-the-bundles-own-archives)).

## Online features

![Online features: a picture of the Library's Games page, the heading ONLINE FEATURES, two lines about downloads, the install ID panel, and the choices Turn on online features and Not now.](images/first-run/online.png)

On the welcome the page word is Welcome and the step is ONLINE, 2 of 3. After
a setup it is Setup, 3 of 4. At Regular
and Large a picture of the Library's Games page sits beside the words, or
above them when the column is too narrow for both. It is drawn live in
the language just chosen, with the player's own games and the version that
is running. No picture of it is shipped with the game. At Compact that
picture is left out, and the words use the whole column. The step stands in
the middle of the page, with as much room above it as below. The
kicker is ONLINE FEATURES, then the heading "Downloads and updates", two
lines, and what the install ID is, as
[downloads.md](downloads.md#the-install-id) describes it:

- Get language packs, mods and map packs from Core Prime.
- OA checks for updates when it starts and when the Library opens.

The step opens on the stored answer, in both games. It is **Not now** when
Check for content updates is Never or Core Prime's install ID is off, and
**Turn on online features** otherwise, as for a player who has never
answered. **Next** on that answer stores nothing, so what
[Settings](settings.md) holds, such as Check for updates at Only when I
ask, stays. **Turn on online features**, chosen over Not now, sets Check for
content updates and Check for updates to Automatically, and turns Core
Prime's install ID on. It does not make an ID: the next download does.
**Not now** sets Check for content updates to Never, sets Check for updates
to Never, and turns Core Prime's install ID off, which forgets an ID a
language pack made on the first step. Built-in languages, and files you
open yourself, keep working either way.

**Back** returns to the language on the welcome, and to the copy on the
five-step walk. After a game played from its own folder, or its demo, there
is no copy to go back to, and **Back** takes no press. Choosing again and pressing **Next**
applies the new choice. The walk is not finished until the last step, or
until **Skip**. **Quit** leaves it unfinished.

## The two buttons

![The main menu dimmed except a spotlight around the Library and Settings buttons, with coach marks 1 Library and 2 Settings, and a panel on the left: THE MAIN MENU · 3 OF 3, Back and Start playing.](images/first-run/buttons.png)

This step lies over the real main menu, dimmed except the two buttons, each
with a ring around it. Two coach marks name them:

1. **Library.** "Switch games here. Get, update and switch mods, map packs
   and languages. A number shows how many packages you have added, besides
   the expansions copied with your game."
2. **Settings.** "Open Annihilation's own settings: controls, graphics, the
   interface's size, downloads and your files."

The panel at the top left shows the step's name and marks, as the bar of the
steps before did. On the welcome walk it says "THE MAIN MENU · 3 OF 3". On the
five-step walk, after a setup on this start, it says "THE MAIN MENU · 4 OF
4". Either way it says "Two buttons for everything Open Annihilation
adds", then: "The Library is where you get mods, map packs and languages.
Settings is where you change how Open Annihilation looks and plays.
Everything else on this menu is the game's own."
The footer stays where the steps before had it: **Quit** or **Skip** at the
left, **Back** and **Start playing** at the bottom right. It ends short of the
two buttons where they stand in the menu's bottom corner.
**Back** returns to online features. **Start playing** finishes the walk.
Escape and Enter do what **Start playing** does, except Enter while the focus
is on **Back** or on **Quit** or **Skip**.

The logo and the intro play after that finish, or after **Skip setup** when
the walk will not return, and before the menu can be used. They do not play
between the steps. A switch that skips the movies skips them on this start
too. A start that does not show the setup plays the movies first, before
the menu, as it always has.

Total Annihilation's intro opens with two seconds of black, while its sound
begins. They are the first 60 frames of the film itself, so the menu's films
seem to pause there after the logo. The game adds no wait between the two.

## In Kingdoms

The first time a player reaches the main menu of Total Annihilation:
Kingdoms, the welcome shows over it: the language, online features and the
buttons, as 1 of 3 to 3 of 3. They are the same three steps, with the same
words, in Kingdoms' colours, and the sample Library plays Kingdoms. The first
two steps fill the window. On the buttons step the menu shows, dimmed,
and the spotlight is around Kingdoms' own Library and Settings buttons, where the
menu draws them at the window's size.

Kingdoms draws every word of the game in its own fonts, so the language step
lists the built-in languages and the language packs those fonts can draw. A
language chosen there is stored as the one chosen in
[Settings](languages.md) is, and both games use it.

After a setup on this start that set up Kingdoms, that setup goes on over
Kingdoms' menu with its last two steps, as 3 of 4 and 4 of 4, still titled
Setup, with its **Quit**, the system's pointer and nothing to go **Back** to.
After one that set up Total Annihilation alone, which has asked for the
language already, the welcome opens at online features, as 2 of 3, and
**Back** returns to the language. **Back** is disabled on the language step, and Escape does nothing
there. **Skip**, or **Start playing** at the end, writes
`open-annihilation.kingdoms.first-run` as `done`. Total Annihilation keeps
its own mark, `open-annihilation.first-run`, so a player who has finished
one game's welcome still sees the other's once. Closing the game during the
welcome writes neither, and the next start shows it again.

**SHOW AGAIN** in Kingdoms' Settings clears Kingdoms' mark alone, and the
welcome opens over the main menu once Settings has closed.

`--first-run` shows the welcome even when it is done. Without it, the welcome
stays hidden in a headless check, in a run that names `--preferences-file`,
`--frames` or `--input-events`, and in an unattended run.

## Keys and controllers

Tab and the arrows move between the controls, and pass over a button that is
switched off. Every step opens with the focus on the choice that is made
now, or on the button that goes on. The first key shows the focus ring
there, and a step that a key opened shows it at once. Enter, or A on a
controller, presses the control with the focus. On the language in use, and
on the online choice that is on, it goes on to the next step. Escape, or B, is **Back** on the online
step, and does nothing on the first step of a walk. On the last step Escape and Enter
finish the walk, as **Start playing** does, but Enter on **Back** goes back. On the language step the
cards are one stop, so Tab and Shift+Tab leave them. The shoulder
buttons, the wheel and the arrows still move the carousel one card,
wrapping at either end.

## Showing it again

Settings › System has **Welcome setup**, with **SHOW AGAIN** and the hint
"Walk through the language, online features and the OA buttons again."
Pressing it and then **OK** clears `open-annihilation.first-run`, and the
walk shows at the next main menu, once the dialog has closed. **Cancel**
leaves the preference. During a game the row is locked, and it says
"Choose from the main menu."

## For a run that is driven

`--first-run` shows the walk even when it is already done, and even in a
run that would otherwise hide it. A stage file's line `first-run language`, `first-run game`, `first-run copying`,
`first-run online` or `first-run buttons` opens that step for a picture. A
stage file without one of those lines does not show the walk.

The file `--input-events` names can hold a member `setup`, which presses
the setup's own window on the first start or after the Library's
**Install**: `events`, a list as `steps` holds, given one at a time while
the setup waits for the player; `locate`, the folder each **Locate…** is
answered with, in order; `copying`, events given one at a time while a
copy's bytes move; and `snapshot`, a PNG file for the last picture.
The run prints `OA setup <step> <index> of <count>`, a line for each game
with its way, `OA setup changed <file>: <size> for <expected>` for each
archive the question about a changed install names, and the control with the
focus. It fails when the events end before the setup does.

The log says `first-run: showing step language` (or `game`, `copying`,
`online`, or `buttons`) when the step opens, and `first-run: not showing:`
with one of `done`, `headless check`, `preferences file`, `benchmark`,
`stage`, `fark` or `unattended` when it stays hidden.

A program that presses the controls finds them as `oa.first-run.` and the
step (`language`, `game`, `copying`, `online` or `buttons`) and the
control. The game step's ways are `game.<game>.locate`, `.copy`, `.demo`
and, with two games, `.tick` and `.another`, where `<game>` is
`totala` or `kingdoms`. The language cards are `oa.first-run.language.card.` and the tag
in lower case, with anything else a hyphen (`de`, `en-xa`). The rest are
`skip`, `back`, `next`, `previous`, `next-card`, `cancel` and `retry` on
the language step; `skip`, `back`, `next` (Copy the game), `locate`
and `source.<index>` on the game step; `skip` and `next` (Pause,
or Continue once the check has finished) on the copying step; `skip`,
`back`, `next`, `on` and `not-now` on the online step; and `skip`, `back` and
`start` on the buttons. On every step that has it, `skip` is **Quit** on a
first start and **Skip** on a re-run. [automation.md](automation.md#the-welcome-setup)
lists them with the other screens.
