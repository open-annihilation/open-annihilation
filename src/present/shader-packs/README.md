# Shader packs

OAShaders: a GLSL fragment stage and its manifest, `oashader.yaml`, in a
folder of their own. A graphics pack lists such folders under `shaders`; a
mod can carry a pack, and a standalone package lives under `Shaders`. Full 3D
compiles each shader on the machine that runs it and draws the units it
chooses with it. Presentation only: nothing here reads or writes the
simulation, a saved game or a random stream. `docs/mods/graphics-pack-standard.md`
is the standard authors write to.

Target `oa-present-shader-packs`, namespace `oa::present::shader_packs`.

## Entry points

- `shader_packs.hpp`: `read_manifest` reads `oashader.yaml`; `check_source`
  checks a source against the interface, line by line, and writes `OA_NAME`,
  `OA_SIDE` and `OA_TAG` as numbers; `load_shader_folder` does both from a
  folder, and is the one way into a shader for a pack, a mod's sub-folder or
  a package of its own. `name_number` is the number a side or unit name is
  given (FNV-1a, case folded).
- `shader_packs/compile.hpp`: `compile_unit_shader` compiles a checked
  shader twice: against the interface alone, so a name the standard does not
  define is refused at the shader's own line, then inside the renderer's
  own unit stage (`stage_text`), whose colour reaches the shader as
  `standard`. It makes SPIR-V for Vulkan 1.0 and Metal shading language 2.1.
  `compiler_built` is false in a build without glslang and SPIRV-Cross; such
  a build refuses every shader with one log line and draws as if none were
  installed.
- `shader_packs/unit_shading.hpp`: `UnitShading` holds the installed unit
  shaders of the game in play, their states (untried, ready, failed), and
  what the match's unit types say (side, name, maximum health, tags, the
  veterancy rule). `choose` picks the shader that draws a unit, by the rule
  for several: the first ready shader, highest pack priority first and the
  later install first among equals, whose `draws` takes the unit; it returns
  the unit block the stage reads. Standalone packages have priority 1001,
  above every graphics pack, with the alphabetically first shader id winning
  among matching packages. `bind_unit_shading` binds the set Full 3D
  draws with; `drawn_by_pack_shader` tells the planners to keep such a unit
  on its full path, as they keep a cloaked one.

## Checking the interface

Every build refuses token pasting (`##`) outside comments and names the
source line. When the compiler is available, `load_shader_folder` also
calls `check_unit_interface` before installing the shader. SPIRV-Cross
reads the compiled declarations, including unused ones. Only the unit
block, the scene sampler, the colour output and the two permitted fragment
built-ins belong to this stage. A refusal names the unexpected resource.

Full 3D checks the interface again when compiling for the device. It also
checks the finished stage before producing Metal text or handing SPIR-V
to the renderer. Only this stage may use the renderer's camera, atlas,
sun mask, vertex inputs and sample masks.

## Who calls it

- `oa-present-materials` reads a pack's shader folders into its lookup
  (`installed_pack.cpp`).
- The live renderer (`src/totala/app`) binds the set, compiles each shader when its
  device first draws, routes the units a shader draws past the card, and
  draws them with the shader over the finished scene.

## Building with the compiler

`OA_SHADER_COMPILER` is `AUTO` (use glslang and SPIRV-Cross's C interface
when CMake finds them), `ON` (require them) or `OFF`. On Ubuntu the packages
are `glslang-dev` and `libspirv-cross-c-shared-dev`. On 64-bit Windows the
default is `ON`, which downloads the pinned sources when CMake configures
and builds both with the engine; on 32-bit Windows it is `OFF`.

## Tests

- `present-shader-packs`: the two reference shaders read from the example
  pack's folders, one refusal of each kind with its line, the name macros,
  the unit block, the rule for several shaders, and both reference shaders
  compiled for Vulkan and Metal, with a broken shader refused at its line.
- `present-shader-packs-validate`: every text that test compiled, compiled
  again with glslangValidator, validated with spirv-val (the engine's own
  SPIR-V too) and written as Metal by spirv-cross; skipped where those tools
  are not installed.
