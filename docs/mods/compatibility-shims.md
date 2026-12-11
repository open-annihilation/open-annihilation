# Compatibility shims

Open Annihilation plays a mod's files as they are written, the way 3.1c
plays them. A **compatibility shim** is the one exception: a small
correction the engine makes, as it loads it, to one exact file of a
published mod whose data cannot work as written, in 3.1c as in the engine,
where what the mod's authors meant is beyond doubt. The mod's files are
never changed on disk.

Shims are a last resort. The fix belongs in the mod, and it is passed to the
mod's authors; a shim lets players play the release they already have until
a corrected one comes out, and it stops applying to that corrected release by
itself.

## The rules

- **Only where 3.1c's behaviour cannot work.** A shim corrects data that
  does not do what it was plainly meant to do in any game, 3.1c included,
  such as a script that compares with the wrong constant. It never changes
  what 3.1c does with data that works, and it adds no behaviour of its own.
- **Exact bytes only.** Each shim names one file by its size and its
  SHA-256, taken of the file as the game reads it from the mod's archives.
  Any other file, a later release of the same mod, or the same file with a
  single byte changed, is left exactly as it is.
- **The smallest correction.** A shim replaces one 32-bit word at a stated
  byte offset, and only when that word holds the value the shim expects; a
  file may have several such words, which apply together or not at all.
- **Always on, and logged.** A shim is not a setting, a standard hack or an
  Enhanced Mode feature: every machine that loads the file applies it. Each
  time a match loads a type whose file a shim corrected, standard error gets
  one line:

  ```text
  open-annihilation: compatibility shim armbrtha-upgrade-height applied to scripts/ARMBRTHA.COB: the Big Bertha finds its Vulcan upgrade (ARMBRTHA_UPG, 1820443 high)
  ```

## Where shims apply

A shim has a kind, which says where the engine applies it. There is one kind
so far:

| Kind | File | Applied |
| --- | --- | --- |
| `unit_script` | a unit's COB script, `scripts/<unit>.cob` | as a match loads the unit type, before the script is parsed; and as the battle room's unit sync hashes the script |

The engine's table is in
[src/data/content-shims](../../src/data/content-shims/README.md).

## Network play, recordings and saves

Every machine with the same mod files applies the same shims at load,
before the match starts, whatever its platform: the SHA-256 and the
replaced word are the same everywhere. Recordings play back through the
same load, so a recording made with a shim plays back with it, and a save
made with one loads with it.

A shim changes no rule of the mod's profile, so the mod's sim hash, its
saves' compatibility and its catalogue entry stay as they were. What keeps
machines that run a file differently apart is the battle room's unit sync,
which compares a checksum of each unit's files between the machines before
a game starts. The checksum of a unit script is taken of the script as the
engine runs it, with its shims applied. A machine whose engine has a shim
for a file therefore reports another checksum for that unit than one whose
engine does not, such as an older Open Annihilation or the original game,
and the unit sync treats the unit as one that differs between them: the
host is told before the game starts, and the unit cannot be built in that
game. The machines never play the unit's script differently. Every other
unit, and every unit of a game in which all machines have the shim, plays
as usual.

A saved game keeps a unit script's identity as the hash of the file as
read, so a save made before a shim was added still loads; from then on the
unit plays with the corrected script. A recording made by an engine
without the shim plays the unit's corrected script when played back by one
with it, so it can play back differently where that unit's corrected part
of the script runs.

## Adding a shim

1. Show that the file cannot work as written: what the data does in 3.1c
   and in the engine, what it was meant to do, and evidence of the intent,
   such as an earlier release of the same mod that has the right value.
2. Take the file as the game reads it, from the archive that wins when the
   mod's archives are read in order, and write down its size, its SHA-256
   and the byte offset, current word and corrected word of each change.
3. Add an entry to `engine_table` in
   `src/data/content-shims/src/content_shims.cpp`: a stable kebab-case id
   that names the correction, the file's path, a
   summary of a few words for the log, the kind, the size, the SHA-256 and
   the word. Keep the entries of one file together.
4. Run `data-content-shims`, which checks the table is usable, and add the
   entry to the list below with its evidence.
5. Where the mod can be installed for the native checks, check the
   corrected behaviour headless, as `native-content-shims` does for the
   shims below.

Like the rest of the engine, a shim never names the mod it corrects: the
file's SHA-256 identifies it, and the shim's id and summary say what it
corrects.

A new kind of file is a new `FileKind` and a call to `apply_shims` where the
engine reads that kind of file, before it decodes it; when the file is part
of the unit sync, the unit sync applies it too, so that machines that run
the file differently keep apart.

## The shims

### The Big Bertha's and the air repair pad's upgrades

A mod's 10.2.0 release lets the Big Bertha build a Vulcan upgrade and the
air repair pad a repair tower upgrade, on their pads (GitHub issue #62). When the build stops, the unit's script looks among the units
near it for the finished upgrade by its model's height (`get UNIT_HEIGHT`)
and takes it in: the Bertha attaches it and becomes the Vulcan, and the pad
carries the repair tower. Both Arm scripts compare with the height of the
matching Core upgrade's model, so the upgrade is never found: it stays
beside the unit as a cloaked unit that can be selected, and the Bertha never
becomes the Vulcan. 3.1c plays these files the same way. The mod's 9.9.7
release's scripts compare with the Arm models' own heights, and the Core
upgrades,
whose scripts compare with their own models, work.

| Id | File | Size | SHA-256 | Word | Written | Corrected |
| --- | --- | --- | --- | --- | --- | --- |
| `armbrtha-upgrade-height` | `scripts/ARMBRTHA.cob` | 25,263 | `042e6486ed1d18508b00f0e2f96db14b30654746b67c3feea345be32da7faa2a` | byte 15,680 | 3,781,490, the height of `CORINT_UPGRADE.3do` | 1,820,443, the height of `ARMBRTHA_UPG.3do` |
| `armasp-upgrade-height` | `scripts/ARMASP.cob` | 12,444 | `1fdfb3b0b7ced097e39cfed5bbcb86400c8f48ba5cde541d4b5019a3554d9b9d` | byte 9,184 | 3,009,819, the height of `CORASP_UPGRADE.3do` | 1,711,415, the height of `ARMASP_UPGRADE.3do` |

Each corrected word is the constant the upgrade search compares with. No
other model of the mod has either corrected height, so each script finds
only its own upgrade. `native-content-shims` plays a headless skirmish of
the mod in which a Bertha and a pad build their upgrades; each upgrade ends
carried by its unit at the piece its script names, and the Bertha's script
holds the Vulcan's state. It needs the mod's folder in
`OA_CONTENT_SHIMS_MOD_DIR` and is skipped without it.

Not corrected: `SIDEDATA.TDF` names `ARMBRTHA_UPGRADE` in the Bertha's
`[CANBUILD]` list, and the mod's computer player files weigh the same name,
but the upgrade's unit is `ARMBRTHA_UPG`. A computer player therefore never
builds the Vulcan upgrade, as in 3.1c. The name is in ten files, so it
is left to the mod.
