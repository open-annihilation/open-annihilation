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

## What is not available yet

- Map packs from the Library cannot be played.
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
