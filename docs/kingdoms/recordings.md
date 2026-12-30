# Kingdoms recordings

Open Annihilation records skirmishes and network games in Kingdoms and
plays them back. In a skirmish it keeps each player's unit updates and
events. In a network game it keeps what your machine sent and received.
The other players are not told and nothing extra is sent, so a game
with players on the original is recorded too.

## Recording

**Settings** › **Replays** › [**Record my games**](../settings.md#replays) is
on until you turn it off. Both games read it, so turning it off in one game
turns it off in both. Recording begins when you start a new skirmish or open
a network battle room. Loading a saved skirmish does not start a recording.

- Files go in **Recordings** in the Kingdoms folder of your Open Annihilation
  folder, in a folder named after the mod, or `default` without one.
- A file is named after the date, time and map: `2026-10-05 1432 Athri Cay.tkd`.
  If the name is taken, ` (2)` is added.
- To choose the name in a network game, type `.record NAME` in the battle room's chat line and press Enter.
  `NAME` is one word of at most 31 bytes. The line stays on your machine. `.record` alone goes back to the date, time and map.
- When the battle opens, the message list says, to you alone, that the game
  is being recorded and under which name, or why it is not.
- `--net-record FILE` records the next skirmish or network game to `FILE`, replacing it,
  whatever the setting says. A run without a window records only this way.

## Watching

Choose **Recordings** on the Play an Opponent screen, or
[**Library**](../library.md) › **Replays** on the main menu. The list has the
recordings of every mod, with the map, the players and the length. Choose one
and press **Watch**. **Stop watching**, on the playback menu, comes back to it.
The Library remembers where you stopped, and **Watch from 11:40** goes on from
there: the battle is played up to that moment without being shown, so a place late
in a long game takes a while to reach. A recording watched to its end starts
at the beginning again.
`--play-demo FILE` plays one from the command line.

Move the pointer to the bottom edge to see the replay bar. **B** pins it.
**Tab** and **Shift+Tab** move between controls. **Enter** or **Space** presses
the focused button. **?** shows the shortcut card.

- **K** or **Pause** pauses or resumes. **S** pauses and steps one tick.
  Choose a speed from ½× to 16×.
- Click or drag on the timeline. **J** and **L** jump ten seconds back or
  forward. Hold **Shift** for a minute. **Ctrl+Home** and **Ctrl+End** jump
  to the start and end. Comma and period visit the markers: a monarch lost,
  a player defeated or gone, and the end.
- Double-click a player’s figures, choose a player from the view menu or cycle
  with **Ctrl+Tab** and
  **Ctrl+Shift+Tab**. **Q** returns to the whole view. The figures beside
  each name are kills and losses. **Chat** toggles recorded messages.
- **Leave** opens the playback menu. At the end the card names who won, or
  that there is no result, and the length of the recording. Watch again or
  return to **Replays**. For a Library recording you can also open **Export**.

A backward jump continues from the nearest moment the battle kept while the
recording played at the viewer's pace: every ten seconds, and past two
minutes only the moment on each minute. A jump to the start begins the
battle again, as does a jump through time that was only skipped. Those
moments share one memory limit of 256 MB, or 96 MB on iOS. While you drag
the handle back, the bar shows the place, and the battle goes there when
you let go.

**Camera** offers **Director** once a timeline of the recording has been
written. Director moves the view to a fight. **Follow their camera** stays
off: a Kingdoms recording holds no camera. **Photo** stays off.

While the list is empty, and under the **Imported** filter, **Open a replay file…**
asks for a `.tkd` file from anywhere on your computer and copies it into
**Recordings** › **Imported**.

Watching takes one of the ten seats, so a recording with ten players cannot
be watched. A recording is also refused, with the reason, if its map is not installed, if it
was played with another mod, or if a newer version of Open Annihilation made it.
When the players of a network game had different unit files, the battle was played with the
units all of them had. A file that does not hold every player's list, such as one player's
relay log, is then refused, because it does not say which units those were.
For a skirmish, Watch restores the mutator loadout and seed used in the battle.
If a required mutator is unavailable, Watch explains why the recording cannot play.

**Export…** writes a copy of the chosen recording, or of each one you marked, into
your Downloads folder or another you choose. The file is a `.tkd` named after
the map, the same bytes as the one in your Recordings folder. Another player opens it with **Open a
replay file…**. A relay log is exported as the `.tkd` it becomes.

**Keep** marks a recording, and the **Kept** filter lists those. **Delete replay**
asks, then moves the file to the system's trash. Kingdoms never removes a
recording by itself.

## Sharing on Core Prime

Under **Library** › **Replays**, choose **On Core Prime** to find a Kingdoms
recording. **Download** checks its size and SHA-256 and saves the shared
`.tkd` under **Recordings** › **Core Prime**. **Watch** gets it if needed
and starts playback. Install the map first, including any map that was sent
in the room. If Core Prime offers only Total Annihilation recordings, the
list says so and Share stays off.

After a recorded **For Fun** battle from the War Room, when Core Prime offers
Kingdoms recordings, the results ask **Share this battle on Core Prime?**.
The question is there when the battle ends, whether or not the Library was
opened in that run. **Share…** opens the Library on that `.tkd` and the share
question. **Not now** returns to the results. A battle with no recording, and
a service that does not offer Kingdoms recordings, do not ask.

To share from the Library, **Sign in**, choose a `.tkd` **On this computer**, then press
**Share on Core Prime…**. Choose **Public** to list the recording or
**Unlisted** to leave it out of the list. Anyone with the link can watch
and download it either way. The file includes chat, even messages to allies
only, and the names of everyone in the room, including spectators and people
who left before the battle. The game sends your file to Core Prime, which
removes private connection messages, network addresses, the room password,
key presses and maps sent in the room before anyone can download it.
Your own file stays unchanged.

Only a player in the battle can ask for a replay to be taken down.
Spectators and people who left before it began can write to Core Prime.

## Core Prime's relay logs

Put a log (`.cgr1`) in the Recordings folder. It is listed as "Core Prime: game N,
player". The first time you watch it, the game writes a `.tkd` of the same name
beside it and lists that from then on. Other logs of the same game in the folder
are joined into it, so put both players' logs there to have the whole game.
`--play-demo` also plays a log by itself, without writing anything.

## The file

Numbers are little-endian. A text is a 16-bit length and that many bytes of
UTF-8 or, for a player's name, the bytes the game sent. At most 1024 bytes
of a header text are kept.

The header:

| Offset | Size | What it holds |
|---|---|---|
| 0 | 4 | `TKD1` |
| 4 | 2 | Version, 1. A reader refuses a later one. |
| 6 | 2 | Size of the whole header, texts included. The first chunk starts here. |
| 8 | 8 | When the recording began, in milliseconds since 1970, UTC |
| 16 | | Five texts: the map, the relay's id for the game, the recording player, the mod's id, and the version of Open Annihilation that wrote the file |

A text is empty when there is nothing to say. An imported log names no map or
mod; its map is in the records. Another text goes at the end and
[raises the version](#changing-the-format).

Chunks follow until the file ends:

| Offset | Size | What it holds |
|---|---|---|
| 0 | 1 | Kind |
| 1 | 1 | Direction in a relay log, seat number starting at 1 in a skirmish, otherwise 0 |
| 2 | 2 | 0 |
| 4 | 4 | Milliseconds since the recording began |
| 8 | 4 | The tick the recording machine was on, 0 before the battle |
| 12 | 4 | Size of the payload, at most 1,048,576 |
| 16 | | The payload |

| Kind | Payload |
|---|---|
| 1, player | The player's 32-bit network id, then the name. These come first. |
| 2, sent | The 32-bit ids of the sender and the recipient (0 for everyone), then the datagram, sealed as the network carries it |
| 3, received | The same |
| 4, left | The 32-bit id of a player who was dropped |
| 5, input | What the recording player did, below |
| 6, relayed | One payload of a relay log, unchanged |
| 7, end | Nothing. The tick is the game's last. No chunk follows. |
| 8, skirmish | One game record from the named seat, including its type byte, without a network envelope |
| 9, mutators | The 32-bit seed followed by the canonical mutator loadout of a skirmish |

A skirmish keeps each combat event at its own chunk tick, including aiming,
firing and launching projectiles. The names and senders use player ids starting
at 1. Death notices keep the original room's seat number starting at 0.
Watch adds 1 to those numbers for kill credit and leaves the no-player value
unchanged.

A reader passes over a kind it does not know. A file without an end, or cut
inside its last chunk, was left by a crash and plays as far as it goes.

An input is 28 bytes:

| Offset | Size | What it holds |
|---|---|---|
| 0 | 1 | 0 the pointer moved, 1 a button went down, 2 a button came up, 3 a key went down, 4 a key came up, 5 a gamepad button went down, 6 a gamepad button came up, 7 the wheel turned |
| 1 | 1 | Added together: 1 right button, 2 middle button, 4 Shift, 8 Control (Command on a Mac), 16 double click, 32 a finger |
| 2 | 2 | The key's scancode, 0 for none |
| 4 | 4 | The key or gamepad button |
| 8 | 8 | The pointer's column and row on the battle's screen |
| 16 | 8 | The left and top of the map on screen, in pixels |
| 24 | 4 | How far the wheel turned, a 32-bit float |

Playback does not use the inputs: the records already hold what they did.

### Changing the format

Core Prime's replay service takes what is private out of a recording before it
shares it. It cannot tell whether something it does not know is private, so it
refuses the file. Each of these therefore raises the version in the header:

- another text in the header, another kind of chunk or input, or another meaning
  of a field;
- another type of game record, or another length of one;
- another message that copies of Open Annihilation send each other, in a frame of
  its own or beside game records.

The change says of each whether it holds anything about a person. The service
learns the new version, and still takes the old ones, before a game that writes it
is released. Until then sharing is refused with the code `later_version`, and the
game tells the player that the recording cannot be shared yet.
