# Kingdoms mods

Kingdoms has its own Mods list in Settings. It is not Total Annihilation's
list. **No Mod** plays the installation as 4.0BB does.

The list is the profiles in two folders: the **Mods** folder of your Open
Annihilation folder, where [the Library](../library.md#downloads-in-kingdoms)
installs mods, and the **Mods** folder inside **Kingdoms** there, where you
can place your own. **Open Mods folder** opens the second. Each profile is a
folder that holds `oamod.yaml`. A profile the loader cannot read, or one for
Total Annihilation, is left off the list. The engine does not change a
profile you placed. The list is read each time Settings opens.

When both folders hold a mod with the same id, one row shows: the copy being
played, or else the Library's.

Choosing a row and pressing OK stores that folder. The next start plays it.
No Mod clears the stored folder. A start that passes `--mod` or `--mod-dir`
keeps that choice for the run. Use `--base-game` to play without the stored
mod for one run. The Library explains the command-line choice and disables
Play now and Switch off. The next ordinary start uses the stored mod again.

The stored key is `open-annihilation.kingdoms.mod-directory`, the same key
the Library uses for a Kingdoms mod folder. Settings does not keep a second
choice.

A profile names the base `tak-30bb`. The profile format is the
[OAMOD standard](oamod-standard.md). Files in the profile's folder, including
an archive beside `oamod.yaml`, layer over 4.0BB.

Kingdoms checks each `.hpi` and `.ufo` file of the installation against the key
in its `Kingdoms.key`, and leaves out one the key does not accept. The archives
in the folder of the mod you chose are not checked, however you chose it: in the
Library, in Settings, or with `--mod` or `--mod-dir`. A mod needs no key file of
its own. With No Mod every archive is checked, as in 4.0BB.

`layout.installation-archives` names archives mounted with the installation,
and a name there is not also mounted with its group. A named archive that
is missing, or that cannot be opened, stops the start. The message names
the archive. The game does not play 4.0BB in its place.

## Making a mod from community files

Kingdoms mounts only the archives its own key has signed. Community files are
not signed, so a mod made of them turns that check off with an empty
`Kingdoms.key` in its folder. A race also needs a place in the game's side
list. `oa-tool kingdoms-mod` does both:

```sh
oa-tool kingdoms-mod "My Race" --game-dir "/path/to/Kingdoms" \
    --side "My Race.side.txt" --ai "My Race.ai"
oa-tool pack "My Race" --out my-race.oamod
```

Put the archives into the folder first, beside `oamod.yaml`. `--side` names a
file that holds one or more `[SIDEn]` sections. Each side goes to the end of
the folder's own `gamedata/sidedata.tdf`, or of the game's when the folder has
none, and takes the next free number whatever number it was written with.
Naming `--side` again adds another race. The game reads 16 sides at most, eight
of them its own. A side the list already holds is refused, and so is one whose
monarch no file holds.

![A battle of a race made into a mod this way. On the left its monarch conjures a tower; on the right its army and its great walking building meet the soldiers of Aramon.](../images/kingdoms/community-race.gif)

*A community race made into a mod with `oa-tool kingdoms-mod`: its monarch conjures (left) and its army fights Aramon's (right).*

`--ai` adds a file's `Weight` and `Limit` lines to `ai/default.txt`, so that
computer players build the new units.

## Standard hacks

A profile can turn on every hack whose page lists Kingdoms under **Games**;
the [list of hacks](README.md) shows them. Some change
only what you see or how you give orders:

- [Select Commander at Start](standard-hacks/ui.select-commander-at-start.md)
  selects your monarch as a battle starts.
- [Self-Destruct Countdown](standard-hacks/ui.self-destruct-countdown.md) shows
  the count a self-destructing unit has left.
- [Megamap](standard-hacks/ui.megamap.md) draws the full map from the map's own
  ground, with your units' radar rings and orders on it.
- [Five-Colour Health Bars](standard-hacks/ui.health-bar-colours.md) shows
  sooner how badly a unit is hurt.
- [Whiteboard](standard-hacks/ui.whiteboard.md) lets you draw a plan on the
  battlefield for your allies.
- [Build Tools](standard-hacks/ui.build-tools.md) lays rows and rings of
  buildings, and [Drawn Move Formations](standard-hacks/ui.move-formations.md)
  spreads your units along a line you draw.
- [Unit Counters](standard-hacks/ui.unit-counters.md) shows how many units a
  transport carries.
- [Chat Layout](standard-hacks/ui.chat-layout.md) places the message list, and
  the players' chat apart from it.
- [Explosion Flash](standard-hacks/ui.explosion-flash.md) dims the flashes
  of explosions or turns them off.
- [Player Mute](standard-hacks/ui.player-mute.md) hides a player's chat or
  drawings.
- [Camera Sharing](standard-hacks/ui.camera-sharing.md) shows on the radar where
  your allies look.
- [Allied Unit Display](standard-hacks/ui.allied-unit-display.md) shows the
  orders of your allies' units on the unit panel.

Others change how a battle is set up or run:

- [Team Start Positions](standard-hacks/setup.team-start-positions.md) starts
  team-mates near each other.
- [AI Player Names](standard-hacks/setup.ai-player-name-format.md) names
  computer players after the player who seats them.
- [Team-Coloured Nanolathe](standard-hacks/ui.team-coloured-nanolathe.md) gives
  the sparkles around a unit being built its owner's colour.
- [Selection Shortcuts](standard-hacks/ui.selection-shortcuts.md) puts the next
  idle builder on Ctrl+B and the next idle building on Ctrl+F.
- [Alliance Menu Everywhere](standard-hacks/teams.alliance-menu-all-game-types.md)
  opens Diplomacy in a skirmish too.
- [Host Stays as Watcher](standard-hacks/network.host-stays-as-watcher.md) keeps
  a defeated host in the battle, so that it goes on for the others.
- [Vote to Remove Players](standard-hacks/network.vote-reject.md) lets the
  players decide who is removed from a network battle.

Every hack is off otherwise, and the game plays as 4.0BB does.

[Resource Panel](standard-hacks/ui.resource-panel.md) and
[Game Speed Range](standard-hacks/console.game-speed-range.md) are started for
Kingdoms but do not work there yet, so a profile for Kingdoms cannot use them.

Most of the others change the rules of a battle:

- **Healing and veterans:** [Repair Rate](standard-hacks/repair.rate.md),
  [Repair Speed](standard-hacks/repair.speed.md),
  [Self-Repair by Hit Points](standard-hacks/repair.heal-per-second.md),
  [Self-Repair by Heal Time](standard-hacks/repair.healtime-self-heal.md) and
  [Veterancy Model](standard-hacks/veterancy.model.md);
  [Veterancy Label](standard-hacks/ui.veterancy-label.md) shows the level.
- **The computer player:** [Attack Wave Size](standard-hacks/ai.attack-wave-size.md),
  [Patrol Group Size](standard-hacks/ai.patrol-group-size.md),
  [Income Multipliers](standard-hacks/ai.income-multipliers.md),
  [Commander Builder Limit](standard-hacks/ai.builder-withhold-threshold.md) and
  [Commander Keeps Orders When Hit](standard-hacks/ai.commander-keeps-orders-when-damaged.md),
  where the commander is the monarch.
- **Sharing:** [Give Commands](standard-hacks/sharing.give-commands.md),
  [ATM Amount](standard-hacks/console.atm-amount.md),
  [Statistics Exclude Shared Income](standard-hacks/economy.stats-exclude-shared-income.md) and
  [Structure Gift Rate Limit](standard-hacks/sharing.structure-gift-rate-limit.md).
- **A player who drops out:** [Take and Give Commands](standard-hacks/sharing.recorder-take-give.md),
  [Take-Over Election](standard-hacks/sharing.take-election.md) and
  [Take Waits for Commander Deaths](standard-hacks/sharing.take-requires-live-commander.md).
- **The start:** [Prebuilt Base](standard-hacks/setup.recorder-prebuilt-base.md).
- **Flyers and shots:** [Guard Respects Hold Position](standard-hacks/air.guard-respects-hold-position.md),
  [Off-Map Aircraft Targets](standard-hacks/air.off-map-targets.md),
  [Stacked Aircraft Damage](standard-hacks/weapons.stacked-aircraft-damage.md),
  [Airborne Wrecks Fall](standard-hacks/units.airborne-wrecks-fall.md) and
  [Retarget Out of Range](standard-hacks/weapons.retarget-out-of-range.md).
- **Limits:** [Projectile Pool](standard-hacks/weapons.projectile-pool.md) and
  [Path Search Budget](standard-hacks/limits.path-search-budget.md).

Some Total Annihilation hacks are not listed because 4.0BB already plays that way:

- [Nanoframes Give No Sight](standard-hacks/intel.nanoframes-give-no-sight.md): a unit sees nothing
  until it is finished.
- [Even Automatic Sharing](standard-hacks/sharing.even-auto-share.md): what a player shares is divided
  evenly among the allies, and what one of them has no room for comes back.
- [Gunships Hover to Strafe](standard-hacks/air.gunships-hover-to-strafe.md): a flyer that hovers to
  attack does so over a point on the ground too, and one that guards goes after enemies near it.
- [High-Arc Ballistics](standard-hacks/weapons.high-arc-ballistic.md): Kingdoms weapons have no
  smallest barrel angle, so a target one arc reaches is never refused for the other.

Settings lists Kingdoms' hacks under **Developer**. While **Enable Developer
Mode** is on, what you change there applies over the mod you play, or over
4.0BB with No Mod. Each mod keeps its own changes. Except for the selection,
the hacks above follow a change at once, in a running battle too. The selection,
and every hack that changes how a battle plays, follow from the next battle. A LAN game keeps the
hacks its room was opened with.
