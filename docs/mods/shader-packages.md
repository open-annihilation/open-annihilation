# Shader packages

An `.oashader` file installs one unit shader. It is a ZIP archive with two
files side by side, `oashader.yaml` and the GLSL source named by `source`.
The manifest's `id` gives the folder name under `Shaders` in the player's
folder. Renaming the archive leaves that id unchanged.

## Build an example

Start with [Damage Flash](../../src/formats/graphics-pack/examples/example-units/shaders/damage-flash/oashader.yaml)
or [Predator Cloak](../../src/formats/graphics-pack/examples/example-units/shaders/predator-cloak/oashader.yaml).
From the repository root, these commands package Damage Flash.

```sh
cd src/formats/graphics-pack/examples/example-units/shaders/damage-flash
zip -j ../damage-flash.oashader oashader.yaml damage-flash.glsl
```

A ZIP made by compressing the enclosing folder also works. Keep just those
two files inside it. Use the exact lower-case file names so the same
package opens on case-sensitive disks.

## Write your own

Choose a new lower-case id and keep it for future versions. The prefix
`own-` is reserved for the player's changes. Give the source a lower-case
file name ending in `.glsl`. For example, save this as `oashader.yaml`.

```yaml
oashader: 1
id: warm-light
name: Warm Light
version: "1.0"
author: {name: Ada}
licence: CC0-1.0
supportedGames: [totala, kingdoms]
stage: unit
draws: all
source: warm-light.glsl
```

Save the following as `warm-light.glsl`.

```glsl
vec4 oa_unit_colour(vec4 standard) {
    return vec4(standard.rgb * vec3(1.0, 0.95, 0.9), standard.a);
}
```

Use your own author and licence. The manifest can take up to 64 KiB and
256 values, and the source up to 256 KiB. See the [unit stage and its
inputs](graphics-pack-standard.md#the-unit-stage) for the source rules.
List every input you read under `inputs`. Omit that key if you only use
the standard colour.

Leaving out `supportedGames` means Total Annihilation. For a shader that
requires the Iron Plague, use these lines in place of the example's
`supportedGames` line.

```yaml
supportedGames: [kingdoms]
requiredExpansions: [iron-plague]
```

## Install or update

Open the package with Open Annihilation, for example with
`open-annihilation --open damage-flash.oashader` from the directory
containing the archive. Confirm **Install** at the main menu. Damage Flash
goes in `Shaders/damage-flash`. **Open folder** shows the installed files.

A different version asks to replace the installed one and keeps the
previous version in `.backup`. Reinstalling the same version replaces
local edits and leaves that backup in place.

A package for another game or one missing a required expansion is refused.
If the source check fails, the message gives the file, line number and
reason. Correct the source and rebuild the archive. A refused update leaves
the installed version in place.

An installed shader draws in Full 3D the next time the game starts, with no
graphics pack needed. It comes before every graphics pack's shaders, and
among installed packages that take the same unit the alphabetically first
`id` draws it. Delete its folder under `Shaders` and start the game again to
remove it. A shader never changes the simulation.

To keep the installed packages and draw without them, set
`open-annihilation.shader-packages` to 0 in the
[preferences file](../settings.md#where-the-settings-are-kept). 1 draws them
again, and is the default. The shaders of a graphics pack are not part of
this setting: they go with the pack's own switch.
