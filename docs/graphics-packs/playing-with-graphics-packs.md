# Playing with graphics packs

A graphics pack changes the picture. The match stays the same. You can
play against someone who has a different pack or none at all.

A pack's models show in every renderer, along with their own pictures and
team colours. Choose **Full 3D** in [Settings › Graphics](../settings.md#graphics)
for replacement textures, terrain, effects and shaders.

## Kingdoms enhanced models

**Kingdoms enhanced models** replaces eleven nearly flat models. Turn
the camera in Full 3D to see the sides of the new buildings.

- Aramon, Taros, Veruna and Zhon each get a **Lodestone** and a
  **Divine Lodestone**.
- Zhon also gets **Sacred Fire** and the **Death Totem**.
- The eleventh model is the **Heart of Thesh**.

Version 0.1.0 needs Open Annihilation 0.9.7 or later and **Total
Annihilation: Kingdoms** or its demo. You can use it without Iron Plague.
Other packs may need an expansion. Check which game a pack is for before
you open it.

## Installing one and seeing it in battle

Check your build first. Some Kingdoms builds read only the map's sun
from a pack. In those builds you can put the pack in place, but you
won't see the new models or the switches in Settings.

To open the `.oagfx` file with Open Annihilation, run this command from
the folder holding the file.

```sh
open-annihilation --game kingdoms --open kingdoms-enhanced-models-0.1.0.oagfx
```

At the main menu, check the name and version, choose **Install**, then
**OK**. A newly installed pack is **On**.

If Kingdoms refuses `--open`, quit the game and unpack the `.oagfx` as a
ZIP file into `Kingdoms/Graphics/kingdoms-enhanced-models` in your
[Open Annihilation folder](../installation/macos.md#where-it-keeps-its-files).
Check that `oagfx.yaml` sits directly inside that folder, then start
Kingdoms again.

Start a skirmish as Aramon. Select your monarch and build a **Lodestone**
on a sacred site. Leave it in view while you try the switch.

## Switching it off or removing it

Open **Settings › Graphics › Graphics packs** during the battle. Set
**Kingdoms enhanced models** to **Off** and press **OK**. Look at the
same Lodestone again. With no other pack replacing it, you see the
original. Switch it back **On** the same way. The game remembers your
choice.

The list shows packs for the game you're playing. A pack that comes
with a mod follows the mod and has no switch of its own.

To remove the pack, quit the game and move the
`Kingdoms/Graphics/kingdoms-enhanced-models` folder to the trash. You
can keep the `.oagfx` file to install it again.

## Making a pack

Start with [Writing a graphics pack](../mods/graphics-pack-guide.md).
It takes one unit from its piece names to a finished pack. The
[graphics pack standard](../mods/graphics-pack-standard.md) lists the
fields and file formats.
