# Kingdoms

You can play from your installed Kingdoms folder or let Open Annihilation
[copy the game](../first-run.md#copying-kingdoms) into **Documents › Open
Annihilation › Kingdoms**. Your saved games go there either way. The
original installation stays as it was.

Open Annihilation checks its own copy at each start. If the main menu
reports a problem, choose **Details…** to see which files differ. To
repair a damaged or missing archive, close the notice and choose
**Settings › Game Content › Copy again from…**. Choose a clean installation
or a supported GOG installer, application or disk image. If an archive has
the wrong size, choose another source.

The game checks the new files before replacing the old ones. If you cancel
or the copy fails, you keep the previous copy. Your saved games, packages
and settings stay in place. Restart Kingdoms to finish the repair: the new
files go in when the game closes, or at the next start if they could not.
If the source has no films or music, a damaged one is still listed; copy
again from a source that has it. For an extra archive listed in Game Content, use **Remove…** beside
its name.

Choosing **The Boneyards and the Darien Crusades** also selects **Extra maps**.
If you copied Kingdoms without them, the battle room names the missing map
and Play waits. Leave the room and use **Settings › Game Content › Copy
again from…** with a source that includes the map, then host the battle
again. A guest without the map can still receive it from the host.

## What you can play

The main menu opens the installed screens. Under the pictures it shows the
game's v4.0BB and, beside that, Open Annihilation and this build's version,
in the menu's own font. Those words stay in English in every language the
menu shows.

- **Play the Machine** starts a skirmish on an installed map, against up
  to seven computer players. You choose the sides, teams, map and rules,
  then command your units with the mouse and the installed keys. **More maps**
  opens the picture browser of the maps installed for that room, including a
  pack's `stem@pack-id`. The arrow keys and the edge of the screen scroll the map.
- **Play the Adventure** opens the books of both campaigns, the Book of
  Darien and The Iron Plague. Every chapter starts, with its films, and
  winning one opens the next. You can save during a chapter and load it
  again.
- **Play an Opponent** hosts or joins a game on the local network, for up
  to eight players, computer players included. The host chooses the map.
  **More maps** there opens the same picture browser.
  Network play needs no extra file: any Kingdoms folder the engine accepts
  will do, including the copy the engine makes. Every player on Open
  Annihilation must have the same mod and profile, and plays the host's
  mutators. The room refuses a player who cannot, and says why.
  A player on the original game can host or join too, without mods or
  mutators and with at most 500 units a side.
  Your network games are recorded, and **Recordings** there plays them
  back ([recordings](recordings.md)).
- **Settings**, the gear, has the settings both games share, Controls,
  Language and Graphics among them, then Games and Mods for
  Kingdoms. **Edit keys…** on Controls changes the keys for both games, and
  **Kingdoms key bindings** on Games opens the same editor at the
  commands of Kingdoms' own key table
  ([Kingdoms' own keys](../keys.md#kingdoms-own-keys)).
  **Atlas of Darien** is on Games ([the Atlas](atlas.md)).
- The **Library**, the button beside the gear, gets mods, mutators, brains,
  graphics packs and key layouts made for Kingdoms
  ([Downloads in Kingdoms](../library.md#downloads-in-kingdoms)).

The mouse wheel scrolls the lists in the menus, such as the battle room's
maps.

![The battle room's list of maps moving down and up again under the pointer as the wheel turns.](../images/kingdoms/mouse-wheel.gif)

*The wheel over the battle room's list of maps.*

The Kingdoms demo plays from its own main menu too: **Play the Machine** on
its map, and the chapter it has under **Play the Adventure**.

![The demo's main menu twice. On the left Play the Machine is pressed and a battle starts, the monarch walking off; on the right Play the Adventure opens the book at chapter 1, and the chapter begins.](../images/kingdoms/demo.gif)

*The Kingdoms demo in Open Annihilation: a skirmish (left) and its chapter (right), both started from the main menu.*

The languages Kingdoms shows are English, French, German, Italian and
Spanish, and any a language pack brings. A pack in a script the game's
own fonts lack, such as Russian, Japanese or Bengali, is drawn in the
modern fonts in every menu, in battle and in chat
([Languages](../languages.md#packs-for-both-games)).

Graphics can be Software, Hardware 2D or Full 3D. A battle opens at the
classic angle. In Full 3D, Alt and a left drag turns the view, and Alt+R
puts the classic angle back ([Camera](../settings.md#camera)). Software and
Hardware 2D stay at the classic angle. Units cast the shadows the original
draws in all three.

## How close it is to the original

The skirmishes, campaigns and saved games below were measured on 64-bit PC
Linux. Where a line says a battle or a mission plays as the original's
does, the two were compared tick by tick.

- **Skirmishes:** test battles of up to thirty minutes, with each of the
  five sides, play as the original's do. Each of the 224 skirmish maps has
  also run a skirmish of up to ten minutes with each side, with the
  player's units left idle.
- **Campaigns:** all 73 missions start. Left without orders for ten
  minutes, about two in three play as the original's do, and the others
  part from it on the way. The engine's own tests win ten missions. The
  rest have not been shown to be winnable.
- **Saved games:** the original's saved games load, and the original loads
  ours.
- **Network games:** Open Annihilation has played hour-long matches with
  itself. With the original game, only short battles of two players have
  been tested, with either one hosting.

## Units and shots of mods

A mod's unit can do things that no unit of the game does, or come with a
file that cannot be read. The scenes below were made for the pictures, with
changed copies of the game's own units.

**A unit that carries another.** A unit's script can attach another unit to
one of its pieces and drop it again, as in the original.

![Kingdoms 4.0BB on the left, Open Annihilation on the right: a drake takes a swordsman off the ground, flies with him and drops him, and flies on](../images/kingdoms/script-attach.gif)

**A shot that leaves smoke.** A weapon with `SmokeTrail` leaves a puff of
smoke behind its shot every `SmokeDelay` ticks, as in the original.

![Kingdoms 4.0BB on the left, Open Annihilation on the right: the arrows of three archers leave trails of smoke on their way to a castle](../images/kingdoms/shot-smoke-trail.gif)

**A model that cannot be read.** A unit or a shot whose model is missing or
cannot be read plays without being drawn. The game's log names the file.
The original stops while it loads.

![Kingdoms 4.0BB on the left stops while loading with a message that names the missing model; Open Annihilation on the right plays the battle, with a knight and arrows that are not drawn](../images/kingdoms/unit-without-model.gif)

**A script that is missing or faulty.** A unit whose script file is missing
or cannot be read still plays, and so does one whose script goes wrong:
only that script stops. The original ends.

![Kingdoms 4.0BB on the left ends when the battle has loaded and its picture goes black; Open Annihilation on the right plays on, with an archer whose script is faulty and a knight whose script file cannot be read, of which only the selection ring shows](../images/kingdoms/unit-without-script.gif)

## What is not available yet

- **New unit shadows** has no effect in Kingdoms. **Sun shadows** need a
  graphics pack that holds a sun for the map, and show only while the view
  is turned.
- In Kingdoms' menus a gamepad's D-pad, bumpers and left stick move the
  focus, and holding a direction repeats. The right trackpad's pointer
  moves onto a control and presses it. The Controller rows for that are
  on the Settings page
  ([Controllers](../controllers.md#menus)).

## What has not been tested

- Play on a Steam Deck, an iPhone, an iPad or a Raspberry Pi. The Steam
  Deck package and the iOS simulator have played a short skirmish.
- Play on Windows 95, where only the main menu has been shown to open.
  Other Windows versions were tested in Wine and in virtual machines.
- Full 3D on Windows' own graphics drivers. It has drawn battles on a Mac's
  graphics card and on an NVIDIA card under Linux.
- The largest installed map, Castle, on a small computer. A thirty-minute
  battle there stays within the memory the engine allows Windows XP and the
  Raspberry Pi 4, but that was measured on a Linux PC, not on either.
- A network game with the original played to its end, or with more than two
  players.
