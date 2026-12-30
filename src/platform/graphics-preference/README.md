# Graphics preference

The graphics card the game asks for on a Windows laptop that has two. Two
targets:

- `oa-platform-graphics-preference`, built on Windows only, with no header:
  nothing in the game calls what is here. It asks the drivers for the
  discrete card.
- `oa-platform-graphics-preference-user`, header
  `oa/platform/graphics_preference/user_gpu_preference.hpp`, namespace
  `oa::platform::user_gpu_preference`: the player's Graphics card setting
  written where Windows' own graphics settings keep their choice for a
  program, which wins over the drivers' values.

## What it does

On a laptop with NVIDIA Optimus or AMD switchable graphics, the drivers start
a program they have no profile for on the processor's own graphics, which
draws the game far more slowly, unless the program's executable exports
one of two values set to 1:

- `NvOptimusEnablement`, a 32-bit unsigned value, read by NVIDIA's drivers;
- `AmdPowerXpressRequestHighPerformance`, an `int`, read by AMD's.

[graphics_preference.cpp](src/graphics_preference.cpp) defines both, exported
as C names. They decide the adapter of the window's renderer, which SDL
makes on the adapter the system offers first; the 3D view's graphics device
already asks SDL for the high-performance one, which ranks a discrete card
first. The `+stats` overlay names the adapter of each
([src/totala/app](../../totala/app/README.md)).

The player's own choice for the program wins over the request: Windows'
Settings › System › Display › Graphics, and the program settings of NVIDIA's
or AMD's control panel. On a computer with one graphics card nothing reads
them.

## The player's choice

The Graphics card setting (`open-annihilation.graphics-card`: Automatic,
Power saving, High performance) is read before the window opens and applies
from the next start ([src/app/startup](../../app/startup/README.md), `graphics_card.cpp`).
On Windows, where SDL's Direct3D renderers take the adapter the system
offers first, it is written as the value Windows' Settings › System ›
Display › Graphics writes: under
`HKEY_CURRENT_USER\Software\Microsoft\DirectX\UserGpuPreferences`, a
text value named by the executable's full path holding
`GpuPreference=1;` (power saving) or `GpuPreference=2;` (high
performance). Windows 10 from its 1803 release reads it as the program
starts, and it overrides the exported values above.

- `apply_choice(existing, choice)` is the value's text with a choice
  applied: Windows' own fields in it (`SwapEffectUpgradeEnable=1;` and the
  like) stay in their order, the GpuPreference field takes the choice where
  it stood or after them, and Automatic (`Choice::system`) takes only that
  field away, the value going where nothing else is left.
  `write_choice(choice, error)` does that to the running executable's value,
  and does nothing on other systems.
- The game writes it with the player's own preferences file only: at start
  for Power saving and High performance, so that a moved game or a value
  cleared in Windows' settings follows the setting again, and when the
  player changes the row, Automatic then removing the game's choice. A start
  on Automatic leaves the value alone, since the player may have set it in
  Windows' own settings; changing the row to Automatic does remove a choice
  the player made there, which is the row's purpose.

On macOS the window's Metal renderer is asked by SDL's
`SDL_RENDER_METAL_PREFER_LOW_POWER_DEVICE` hint, set to 1 or 0 before the
renderer is made; Automatic sets nothing, which keeps SDL's own default (it
takes the built-in card, whatever its documentation says). SDL's `gpu`
renderer is asked by `SDL_RENDER_GPU_LOW_POWER` the same way, and the
graphics devices of the 3D view through SDL's device property
([render-probe](../render-probe/README.md)). On Linux the device property
covers the 3D view's device. The window's OpenGL renderer takes the card its
drivers choose, which has no property to name: a choice other than Automatic
asks for it through the drivers' environment variables (`DRI_PRIME` and
`MESA_VK_DEVICE_SELECT` for Mesa, NVIDIA's offload variables for its own
driver), set before the window opens when the machine lists two cards or more
([render-probe](../render-probe/README.md), `linux_gpu_environment`).

## Invariants

- The drivers read the export table of the executable that started the
  process, never a library's, so the values are objects of
  `open-annihilation.exe` itself. The module is an object library that
  `oa-game` links directly, which puts its object in the program whole: an
  object of a static library that nothing calls would be left out of the
  link. Linking it into a library, or into another program, asks for
  nothing.
- Exported names are roots of the link, so `--gc-sections` and the Visual
  Studio linker's removal of unused data keep them, and stripping the
  program's symbols leaves its export table as it was.

## Tests

`platform-graphics-preference-user` checks `apply_choice`: a new value for each
choice, a change in place, Automatic removing the value or only its field,
Windows' own fields kept in order, untidy text (a second field, an empty
one, a missing last semicolon, another letter case) tidied, and that a
field whose name only begins with GpuPreference is another; and that the
write does nothing outside Windows. The registry write itself has no
automated test.

For the exported values none run automatically: the drivers' choice cannot be seen from inside the
game, and a computer with one graphics card ignores the values. The export
table of a built `open-annihilation.exe` lists both, as
`x86_64-w64-mingw32-objdump -p open-annihilation.exe` shows; a program
without them exports nothing.

## Known limitations

- On Linux the variables are a request too: a variable the game's own
  environment already has wins over the setting, and a session whose display
  is on the separate card, or drivers that ignore the variables, still draw
  the window there. The Graphics card row's hint then names the card the
  window is drawn on.
- The values are a request. A profile the driver has for the program, or a
  laptop set to use only one of its graphics cards, overrides it, as the
  player's own choice does.
