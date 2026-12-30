// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// An OAShader: one GLSL fragment stage and its manifest, `oashader.yaml`,
// in a folder of their own. A graphics pack lists such folders under
// `shaders`; a mod or a standalone package names a folder the same way. A
// shader is found by its folder and read by load_shader_folder, whoever
// holds the folder. Full 3D compiles it (shader_packs/compile.hpp) and draws
// the units it chooses with it (shader_packs/unit_shading.hpp). Presentation
// only: nothing here reads or writes the simulation, a saved game or a
// random stream.

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::present::shader_packs {

/// The manifest's file name inside a shader's folder.
inline constexpr std::string_view manifest_file = "oashader.yaml";
/// The format number a manifest's `oashader` key holds.
inline constexpr int64_t format_version = 1;
/// The most bytes of a manifest.
inline constexpr std::size_t most_manifest_bytes = 64u * 1024u;
/// The most values (scalars, mappings and lists) of a manifest.
inline constexpr std::size_t most_manifest_values = 256;
/// The most bytes of a shader's source.
inline constexpr std::size_t most_source_bytes = 256u * 1024u;
/// The most distinct tags one shader may name with OA_TAG: one bit each of
/// the `oa_tags` word.
inline constexpr std::size_t most_tags = 32;
/// The most bytes of an id, of a name and of one name inside OA_NAME,
/// OA_SIDE or OA_TAG.
inline constexpr std::size_t most_id_bytes = 64;
/// The most bytes of a licence or a description.
inline constexpr std::size_t most_text_bytes = 2000;

/// The draw stage a shader replaces the colour of.
enum class Stage : uint8_t {
    unit, ///< a unit's model, fragment by fragment
};

/// Which drawn units a unit shader draws.
enum class Draws : uint8_t {
    all,        ///< every unit drawn
    cloaked,    ///< a unit drawn cloaked
    damaged,    ///< a unit hit within the last eight seconds (oa_damage above 0)
    unfinished, ///< a unit still being built
};

/// One input a shader may read, as the manifest's `inputs` names it. Each is
/// a bit of Manifest::inputs.
enum class Input : uint8_t {
    health,      ///< `oa_health`
    build,       ///< `oa_build`
    cloaked,     ///< `oa_cloaked`
    veterancy,   ///< `oa_veterancy`
    team_colour, ///< `oa_team_colour`
    side,        ///< `oa_side`
    unit_name,   ///< `oa_unit_name`
    tags,        ///< `oa_tags`
    damage,      ///< `oa_damage`
    time,        ///< `oa_time`
    world,       ///< `oa_world`
    screen,      ///< `oa_screen` and `oa_texel`
    scene,       ///< `oa_scene`
};

/// How many inputs there are.
inline constexpr std::size_t input_count = 13;

/// One input's manifest word and the GLSL names it lets a shader use.
struct InputName {
    Input input{Input::health};
    std::string_view word{};   ///< as `inputs` lists it
    std::string_view first{};  ///< the GLSL name
    std::string_view second{}; ///< a second GLSL name it brings; empty for none
};

/// Every input, in Input order.
inline constexpr std::array<InputName, input_count> input_names{{
    {Input::health, "health", "oa_health", {}},
    {Input::build, "build", "oa_build", {}},
    {Input::cloaked, "cloaked", "oa_cloaked", {}},
    {Input::veterancy, "veterancy", "oa_veterancy", {}},
    {Input::team_colour, "team-colour", "oa_team_colour", {}},
    {Input::side, "side", "oa_side", {}},
    {Input::unit_name, "unit-name", "oa_unit_name", {}},
    {Input::tags, "tags", "oa_tags", {}},
    {Input::damage, "damage", "oa_damage", {}},
    {Input::time, "time", "oa_time", {}},
    {Input::world, "world", "oa_world", {}},
    {Input::screen, "screen", "oa_screen", "oa_texel"},
    {Input::scene, "scene", "oa_scene", {}},
}};

/// The bit of Manifest::inputs that stands for an input.
///
/// @param input the input
/// @return its bit
[[nodiscard]] constexpr uint32_t input_bit(Input input) noexcept {
    return uint32_t{1} << static_cast<uint32_t>(input);
}

/// What `oashader.yaml` holds.
struct Manifest {
    std::string id{};           ///< lower-case kebab-case, 1 to 64 bytes
    std::string name{};         ///< 1 to 64 bytes, no control character
    std::string version{};      ///< a mutator version, such as "1.0"
    std::string author{};       ///< the author's name, 1 to 128 bytes
    std::string author_email{}; ///< empty when unwritten
    std::string licence{};      ///< 1 to 2000 bytes
    std::string description{};  ///< empty when unwritten
    std::string source{};       ///< the source file's name in the folder, ending in .glsl
    Stage stage{Stage::unit};
    Draws draws{Draws::all};
    uint32_t inputs{}; ///< the inputs it reads, one input_bit each

    std::vector<std::string> supported_games{}; ///< defaults to totala
    std::vector<std::string> required_expansions{};
};

/// A shader read and checked: its manifest and the source ready for the
/// compiler, OA_NAME, OA_SIDE and OA_TAG already written as numbers.
struct Shader {
    Manifest manifest{};
    std::string source{};            ///< the checked source, its lines as written
    std::vector<std::string> tags{}; ///< the tags OA_TAG names, bit 0 first, lower case
};

/// Reads a manifest.
///
/// Strict YAML as a graphics pack's manifest is: one document, no anchors,
/// aliases, tags, merge keys or block scalars. A key the standard does not
/// name is refused.
///
/// @param bytes the manifest's text
/// @param[out] manifest the manifest; unchanged when it is refused
/// @param[out] error `oashader.yaml:LINE: WHY` for the first problem
/// @return true when it was read
[[nodiscard]] bool
read_manifest(std::span<const uint8_t> bytes, Manifest& manifest, std::string& error);

/// Checks a shader's source against its manifest, and writes OA_NAME,
/// OA_SIDE and OA_TAG as numbers.
///
/// Refused, with the line named: a byte outside printable ASCII, tab, line
/// feed and carriage return; a directive other than #define, #undef, #if,
/// #ifdef, #ifndef, #elif, #else and #endif; a `layout`, `uniform`,
/// `buffer`, `shared`, `attribute` or `varying` qualifier; an `in`, `out` or
/// `inout` outside a function's parameters; a `gl_` name other than
/// gl_FragCoord and gl_FrontFacing; an `oa_` or `OA_` name the standard does
/// not define; an input the manifest's `inputs` does not list; more than
/// most_tags tags; and a source with no `oa_unit_colour`.
///
/// @param manifest the shader's manifest
/// @param text the source
/// @param[out] shader the shader; unchanged when refused
/// @param[out] error `SOURCE:LINE: WHY`
/// @return true when the source was accepted
[[nodiscard]] bool check_source(
    const Manifest& manifest, std::span<const uint8_t> text, Shader& shader, std::string& error
);

/// Reads a shader from its folder: the manifest, then its source.
///
/// This is the one way into a shader, for a graphics pack, a mod's
/// sub-folder or a package of its own.
///
/// @param folder the folder holding `oashader.yaml`
/// @param[out] shader the shader; unchanged when refused
/// @param[out] error why it was refused, naming the file and line
/// @param playing_id the base game to check before reading the source, or empty for any
/// @return true when it was read and checked. A different game returns false with no error.
[[nodiscard]] bool load_shader_folder(
    const std::filesystem::path& folder,
    Shader& shader,
    std::string& error,
    std::string_view playing_id = {}
);

/// The number a unit's side or name, or a name in OA_NAME or OA_SIDE, is
/// given to a shader: 32-bit FNV-1a over its bytes, ASCII letters folded to
/// lower case.
///
/// @param name the name
/// @return its number
[[nodiscard]] uint32_t name_number(std::string_view name) noexcept;

/// The manifest word of a Draws value.
///
/// @param draws the value
/// @return its word, such as "cloaked"
[[nodiscard]] std::string_view draws_word(Draws draws) noexcept;

} // namespace oa::present::shader_packs
