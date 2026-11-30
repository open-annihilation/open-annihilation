#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Make the live renderer's shaders from their GLSL sources, or check them.

The live renderer (src/app/renderer_live_gpu.cpp) draws through SDL's GPU
interface, which takes a shader in the language of the graphics interface it
runs on. Each stage is written once, in Vulkan's GLSL, in src/app/shaders/:

  live_scene_vertex.glsl      the scene's vertices
  live_scene_fragment.glsl    the scene's terrain, sprites, models and water
  live_resolve_vertex.glsl    the supersampling resolve's triangle, which
                              the lights pass draws too
  live_resolve_fragment.glsl  the resolve's mean of each block
  live_surface_fragment.glsl  the surface the lights reach under each
                              pixel, drawn after the scene's vertex stage
  live_lights_fragment.glsl   the lights' light, glow and heat over the
                              picture
  live_depth_fragment.glsl    depth of field and haze by camera depth,
                              over the picture, after the lights
  live_overlay_fragment.glsl  what the processor painted over the turned
                              view added to the picture, and the display
                              gamma
  live_marker_vertex.glsl     strategic markers' CPU-placed corners, drawn
                              through the scene's camera and fragment stages
  live_model_vertex.glsl      the models the card keeps: a unit's triangle
                              corner from its type's, for the scene's and
                              the surface's fragment stages
  live_shadow_cast_vertex.glsl
  live_shadow_cast_fragment.glsl
                              the units' shadows cast from those models
                              into the shadows' map
  live_shadow_vertex.glsl
  live_shadow_fragment.glsl   the ground drawn again, darkened by the
                              shadows' map

and this makes, for each, the forms the renderer embeds, in
src/app/renderer_live_shaders.inc. The card's piece transforms
(src/app/card_transform_gpu.cpp) have one compute stage of their own,

  card_transform_compute.glsl each vertex placed through its pieces as the
                              model runtime places it, in 32-bit integers

in src/app/card_transform_shaders.inc, made the same way. Legacy 3D
(src/app/renderer_legacy_gpu.cpp), the turned view as 0.9.3 drew it, keeps
0.9.3's stages in src/app/shaders/legacy-3d/, with

  live_shadow_procedural_vertex.glsl
                              the units' shadows cast from mixed retained
                              corner patterns

beside its own copies of the stages above, in
src/app/renderer_legacy_shaders.inc. Each file is made the same way:

  SPIR-V    glslangValidator compiles the source for Vulkan 1.0, its
            functions inlined (-Os) so that no form names the copies of
            their arguments, and spirv-val validates it
  MSL       spirv-cross writes the SPIR-V as Metal shading language 2.1,
            each resource at its binding's index, as SDL binds them

Resources keep SDL's layout in every form: a vertex stage's uniform blocks
in set 1, a fragment stage's samplers in set 2 and uniform blocks in set 3,
each at its slot as binding; a compute stage's read-only storage buffers in
set 0 and its written ones in set 1, which Metal numbers after the read-only
ones. The file holds the tools' versions; it is
committed, so building the game needs none of them. Run this again when a
source changes.

--check makes the files afresh in memory and compares them with the ones
committed. The live-shaders test runs it.

Exit status: 0 when the file was made, or --check found it as made; 1 when
--check finds it differs or a tool fails; 77 when --check finds a tool
missing or of another version than the file's, which ctest reports as
skipped.
"""
import argparse
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SHADERS = ROOT / "src" / "app" / "shaders"
OUTPUT = ROOT / "src" / "app" / "renderer_live_shaders.inc"
CARD_OUTPUT = ROOT / "src" / "app" / "card_transform_shaders.inc"
LEGACY_SHADERS = SHADERS / "legacy-3d"
LEGACY_OUTPUT = ROOT / "src" / "app" / "renderer_legacy_shaders.inc"
# Each stage: the source's name, its stage for glslangValidator, and the
# name of the arrays the file gives it.
STAGES = (
    ("live_scene_vertex", "vert"),
    ("live_scene_fragment", "frag"),
    ("live_resolve_vertex", "vert"),
    ("live_resolve_fragment", "frag"),
    ("live_surface_fragment", "frag"),
    ("live_lights_fragment", "frag"),
    ("live_depth_fragment", "frag"),
    ("live_overlay_fragment", "frag"),
    ("live_marker_vertex", "vert"),
    ("live_model_vertex", "vert"),
    ("live_shadow_cast_vertex", "vert"),
    ("live_shadow_cast_fragment", "frag"),
    ("live_shadow_vertex", "vert"),
    ("live_shadow_fragment", "frag"),
)
CARD_STAGES = (("card_transform_compute", "comp"),)
# Legacy 3D's stages: 0.9.3's, in its order.
LEGACY_STAGES = STAGES[:12] + (("live_shadow_procedural_vertex", "vert"),) + STAGES[12:]
# Each file: where it goes, its stages, what its first lines say of it and
# the folder its sources are in.
OUTPUTS = (
    (OUTPUT, STAGES, ("The live renderer's shaders", "renderer_live_gpu.cpp", SHADERS)),
    (CARD_OUTPUT, CARD_STAGES,
     ("The card transform's shaders", "card_transform_gpu.cpp", SHADERS)),
    (LEGACY_OUTPUT, LEGACY_STAGES,
     ("Legacy 3D's shaders", "renderer_legacy_gpu.cpp", LEGACY_SHADERS)),
)
TOOLS = ("glslangValidator", "spirv-val", "spirv-cross")
# The Metal shading language version spirv-cross writes, as it takes it:
# 2.1, which every Mac the game runs on has.
MSL_VERSION = "20100"
# Bytes of SPIR-V on each line of the file.
BYTES_PER_LINE = 16
# The most bytes of MSL one raw string of the file holds; a longer stage is
# written as adjacent raw strings, which the compiler joins. Visual C++ takes
# no single string literal longer than 16380 bytes.
MSL_PIECE_BYTES = 16000
# The most bytes of MSL a stage may hold: what Visual C++ takes in adjacent
# string literals joined.
MSL_STAGE_BYTES = 65535
SKIPPED = 77
SPIRV_HEADER_WORDS = 5
SPIRV_OP_DECORATE = 71
SPIRV_OP_CAPABILITY = 17
SPIRV_OP_TYPE_INT = 21
SPIRV_OP_TYPE_FLOAT = 22
SPIRV_CAPABILITY_FLOAT64 = 10
SPIRV_CAPABILITY_INT64 = 11
SPIRV_CAPABILITY_INT64_ATOMICS = 12
SPIRV_WIDE_CAPABILITIES = frozenset((SPIRV_CAPABILITY_FLOAT64, SPIRV_CAPABILITY_INT64,
                                    SPIRV_CAPABILITY_INT64_ATOMICS))
ROOT_PREFIX_STAGES = frozenset(("live_model_vertex", "live_shadow_cast_vertex",
                                "live_shadow_procedural_vertex", "card_transform_compute"))
SPIRV_DECORATION_BINDING = 33
SPIRV_DECORATION_DESCRIPTOR_SET = 34


def tool_versions():
    """Reads the versions of the tools.

    @return the text the file records them by, one line a tool
    """
    lines = []
    glslang = subprocess.run(["glslangValidator", "--version"], capture_output=True, text=True,
                             check=True).stdout
    lines.append(next(line for line in glslang.splitlines() if line.startswith("Glslang Version:")))
    tools = subprocess.run(["spirv-val", "--version"], capture_output=True, text=True, check=True)
    lines.append(tools.stdout.splitlines()[0])
    cross = subprocess.run(["spirv-cross", "--revision"], capture_output=True, text=True, check=True)
    lines.append("spirv-cross " + " ".join((cross.stdout + cross.stderr).split()))
    return lines


def storage_msl_bindings(data, name, first_buffer, storage_count):
    """Places a vertex stage's storage buffers after its Metal uniforms.

    SDL uses descriptor sets to separate SPIR-V uniforms and storage, but
    Metal buffer slots share one index. Only the temporary input for MSL
    changes; the committed SPIR-V keeps its original resource bindings.

    @param data the stage's validated SPIR-V
    @param name the stage's name, for errors
    @param first_buffer the first Metal buffer slot after the uniforms
    @param storage_count the consecutive storage bindings starting at zero
    @return SPIR-V with only the storage buffers' Metal bindings shifted
    """
    words = list(struct.unpack(f"<{len(data) // 4}I", data))
    bindings = {}
    at = SPIRV_HEADER_WORDS
    while at < len(words):
        count = words[at] >> 16
        if count == 0 or count > len(words) - at:
            raise RuntimeError(f"{name}: invalid SPIR-V instruction")
        if words[at] & 0xffff == SPIRV_OP_DECORATE:
            if count < 3:
                raise RuntimeError(f"{name}: invalid SPIR-V decoration")
            decoration = words[at + 2]
            if decoration in (SPIRV_DECORATION_BINDING, SPIRV_DECORATION_DESCRIPTOR_SET):
                places = bindings.setdefault(words[at + 1], {})
                if count != 4 or decoration in places:
                    raise RuntimeError(f"{name}: duplicate or invalid resource binding")
                places[decoration] = at + 3
        at += count
    storage = []
    for places in bindings.values():
        if set(places) != {SPIRV_DECORATION_BINDING, SPIRV_DECORATION_DESCRIPTOR_SET}:
            raise RuntimeError(f"{name}: incomplete resource binding")
        if words[places[SPIRV_DECORATION_DESCRIPTOR_SET]] == 0:
            storage.append(places[SPIRV_DECORATION_BINDING])
    if len(storage) != storage_count or sorted(words[place] for place in storage) != list(
            range(storage_count)):
        raise RuntimeError(f"{name}: expected consecutive storage bindings in set zero")
    for place in storage:
        words[place] += first_buffer
    return struct.pack(f"<{len(words)}I", *words)


def compute_msl_bindings(data, name, read_only_count):
    """Places a compute stage's written storage buffers after its read-only ones.

    SDL takes a compute stage's read-only storage in set 0 and its written
    storage in set 1, each from binding zero, but Metal numbers every buffer
    in one index: the read-only ones first. Only the temporary input for MSL
    changes; the committed SPIR-V keeps its original resource bindings.

    @param data the stage's validated SPIR-V
    @param name the stage's name, for errors
    @param read_only_count the stage's read-only storage buffers, bindings 0 on
    @return SPIR-V with only the written buffers' bindings shifted
    """
    words = list(struct.unpack(f"<{len(data) // 4}I", data))
    bindings = {}
    at = SPIRV_HEADER_WORDS
    while at < len(words):
        count = words[at] >> 16
        if count == 0 or count > len(words) - at:
            raise RuntimeError(f"{name}: invalid SPIR-V instruction")
        if words[at] & 0xffff == SPIRV_OP_DECORATE:
            if count < 3:
                raise RuntimeError(f"{name}: invalid SPIR-V decoration")
            decoration = words[at + 2]
            if decoration in (SPIRV_DECORATION_BINDING, SPIRV_DECORATION_DESCRIPTOR_SET):
                places = bindings.setdefault(words[at + 1], {})
                if count != 4 or decoration in places:
                    raise RuntimeError(f"{name}: duplicate or invalid resource binding")
                places[decoration] = at + 3
        at += count
    sets = {0: [], 1: []}
    for places in bindings.values():
        if set(places) != {SPIRV_DECORATION_BINDING, SPIRV_DECORATION_DESCRIPTOR_SET}:
            raise RuntimeError(f"{name}: incomplete resource binding")
        kept_set = words[places[SPIRV_DECORATION_DESCRIPTOR_SET]]
        if kept_set not in sets:
            raise RuntimeError(f"{name}: a compute stage's resource outside sets 0 and 1")
        sets[kept_set].append(places[SPIRV_DECORATION_BINDING])
    for kept_set, places in sets.items():
        if sorted(words[place] for place in places) != list(range(len(places))):
            raise RuntimeError(f"{name}: expected consecutive storage bindings in set {kept_set}")
    if len(sets[0]) != read_only_count:
        raise RuntimeError(f"{name}: expected {read_only_count} read-only storage buffers")
    for place in sets[1]:
        words[place] += read_only_count
    return struct.pack(f"<{len(words)}I", *words)


def check_root_prefix_widths(name, spirv, msl):
    """Refuse native wide arithmetic in the portable root-prefix stages.

    @param name the compiled stage
    @param spirv validated SPIR-V bytes
    @param msl the translated Metal source
    """
    if name not in ROOT_PREFIX_STAGES:
        return
    words = struct.unpack(f"<{len(spirv) // 4}I", spirv)
    at = SPIRV_HEADER_WORDS
    while at < len(words):
        count = words[at] >> 16
        opcode = words[at] & 0xffff
        if count == 0 or count > len(words) - at:
            raise RuntimeError(f"{name}: invalid SPIR-V instruction")
        if opcode in (SPIRV_OP_TYPE_INT, SPIRV_OP_TYPE_FLOAT) and words[at + 2] > 32:
            raise RuntimeError(f"{name}: root-prefix arithmetic requires a wide SPIR-V type")
        if opcode == SPIRV_OP_CAPABILITY and words[at + 1] in SPIRV_WIDE_CAPABILITIES:
            raise RuntimeError(f"{name}: root-prefix arithmetic requires a wide SPIR-V capability")
        at += count
    if re.search(r"\b(?:u?long[234]?|double[234]?|u?int64_t)\b", msl):
        raise RuntimeError(f"{name}: root-prefix arithmetic requires a wide Metal type")


def compile_stage(name, stage, scratch, sources=SHADERS):
    """Compiles one stage into its two forms.

    @param name the source's name, without .glsl
    @param stage its stage for glslangValidator
    @param scratch a directory for the tools' files
    @param sources the folder the source is in
    @return (the SPIR-V's bytes, the MSL's text)
    """
    source = sources / f"{name}.glsl"
    spirv = scratch / f"{name}.spv"
    msl = scratch / f"{name}.metal"
    for command in (
        ["glslangValidator", "-V", "-Os", "--target-env", "vulkan1.0", "-S", stage, "-o",
         str(spirv), str(source)],
        ["spirv-val", "--target-env", "vulkan1.0", str(spirv)],
        ["spirv-cross", str(spirv), "--msl", "--msl-version", MSL_VERSION,
         "--msl-decoration-binding", "--output", str(msl)],
    ):
        # Each vertex stage with uniform blocks and storage buffers: Metal's
        # first buffer after its uniform slots, and its storage buffers.
        metal_storage = {
            "live_marker_vertex": (2, 1),
        }
        # The live renderer's model and shadow cast stages take the draw's
        # own uniform slot after the camera's and the markers'; Legacy 3D's
        # copies of them, as 0.9.3 made them, take none, and its procedural
        # shadow stage has its own.
        if sources == SHADERS:
            metal_storage["live_model_vertex"] = (3, 2)
            metal_storage["live_shadow_cast_vertex"] = (3, 2)
        else:
            metal_storage["live_shadow_procedural_vertex"] = (1, 3)
        # Each compute stage's read-only storage buffers.
        metal_compute = {
            "card_transform_compute": 4,
        }
        if name in metal_storage and command[0] == "spirv-cross":
            metal_spirv = scratch / f"{name}.msl.spv"
            metal_spirv.write_bytes(storage_msl_bindings(
                spirv.read_bytes(), name, *metal_storage[name]))
            command[1] = str(metal_spirv)
        if name in metal_compute and command[0] == "spirv-cross":
            metal_spirv = scratch / f"{name}.msl.spv"
            metal_spirv.write_bytes(compute_msl_bindings(
                spirv.read_bytes(), name, metal_compute[name]))
            command[1] = str(metal_spirv)
        result = subprocess.run(command, capture_output=True, text=True)
        if result.returncode != 0:
            raise RuntimeError(f"{' '.join(command)}:\n{result.stdout}{result.stderr}")
    data, metal = spirv.read_bytes(), msl.read_text()
    check_root_prefix_widths(name, data, metal)
    return data, metal


def msl_pieces(lines):
    """Splits a stage's MSL into the raw strings the file writes it as.

    Each piece ends at the end of a line and holds at most MSL_PIECE_BYTES,
    a newline before the first line among them, so that the pieces joined
    are the stage's text after one newline.

    @param lines the MSL's lines
    @return each piece's lines; a piece after the first carries on the line
            its raw string opens on
    """
    pieces = [[]]
    size = 1
    for line in lines:
        if len(line) + 1 > MSL_PIECE_BYTES:
            raise RuntimeError(f"a line of MSL is longer than {MSL_PIECE_BYTES} bytes")
        if pieces[-1] and size + len(line) + 1 > MSL_PIECE_BYTES:
            pieces.append([])
            size = 0
        pieces[-1].append(line)
        size += len(line) + 1
    return pieces


def file_text(versions, forms, described=OUTPUTS[0][2]):
    """Writes a file the renderer includes.

    @param versions the tools' versions, one line each
    @param forms each stage's name, SPIR-V and MSL, in its stages' order
    @param described what the file holds, the source that includes it and the
        folder its sources are in
    @return the file's text
    """
    holds, includer, sources = described
    out = [
        "// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT",
        "// SPDX-License-Identifier: GPL-3.0-only",
        "",
        f"// {holds}, made by tools/make_live_shaders.py from",
        f"// {sources.relative_to(ROOT).as_posix()}/*.glsl; make them again rather than editing "
        "them here.",
        f"// {includer} includes this in its own namespace. Made with:",
    ]
    out += [f"//   {line}" for line in versions]
    for name, spirv, msl in forms:
        if ")msl\"" in msl:
            raise RuntimeError(f"{name}: the MSL holds the raw string's end")
        lines = msl.rstrip("\n").split("\n")
        if sum(len(line) + 1 for line in lines) + 1 > MSL_STAGE_BYTES:
            raise RuntimeError(f"{name}: the MSL is longer than {MSL_STAGE_BYTES} bytes")
        out.append("")
        out.append(f"/// {name}.glsl as SPIR-V for Vulkan 1.0.")
        out.append(f"alignas(4) constexpr unsigned char {name}_spirv[] = {{")
        for start in range(0, len(spirv), BYTES_PER_LINE):
            chunk = spirv[start:start + BYTES_PER_LINE]
            out.append("    " + " ".join(f"0x{byte:02x}," for byte in chunk))
        out.append("};")
        out.append(f"/// {name}.glsl as Metal shading language; its entry point is main0.")
        out.append(f"constexpr char {name}_msl[] = R\"msl(")
        pieces = msl_pieces(lines)
        for index, piece in enumerate(pieces):
            if index == 0:
                out += piece
            else:
                out.append("R\"msl(" + piece[0])
                out += piece[1:]
            out.append(")msl\";" if index == len(pieces) - 1 else ")msl\"")
    return "\n".join(out) + "\n"


def make(stages=STAGES, described=OUTPUTS[0][2]):
    """Makes a file's text from the sources.

    @param stages the file's stages
    @param described what the file holds, the source that includes it and the
        folder its sources are in
    @return the text
    """
    with tempfile.TemporaryDirectory() as scratch:
        forms = [(name, *compile_stage(name, stage, Path(scratch), described[2]))
                 for name, stage in stages]
    return file_text(tool_versions(), forms, described)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--check", action="store_true",
                        help="compare the committed file with the sources")
    arguments = parser.parse_args()
    missing = [tool for tool in TOOLS if shutil.which(tool) is None]
    if missing:
        print(f"make_live_shaders: {', '.join(missing)} not found", file=sys.stderr)
        return SKIPPED if arguments.check else 1
    made = []
    try:
        for output, stages, described in OUTPUTS:
            if arguments.check:
                committed = output.read_text()
                header = committed.split("\n\n", 2)[1].splitlines()
                recorded = [line[len("//   "):] for line in header if line.startswith("//   ")]
                if recorded != tool_versions():
                    print("make_live_shaders: skipped: the tools are not the versions "
                          f"{output.relative_to(ROOT)} was made with", file=sys.stderr)
                    return SKIPPED
            made.append((output, make(stages, described)))
    except (RuntimeError, subprocess.CalledProcessError, StopIteration, OSError) as error:
        print(f"make_live_shaders: {error}", file=sys.stderr)
        return 1
    if arguments.check:
        for output, text in made:
            if text != output.read_text():
                print(f"make_live_shaders: {output.relative_to(ROOT)} is not what the sources "
                      "make; run tools/make_live_shaders.py", file=sys.stderr)
                return 1
        print("make_live_shaders: the shaders are as their sources make them")
        return 0
    for output, text in made:
        output.write_text(text)
        print(f"make_live_shaders: wrote {output.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
