// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Compiling a checked shader (shader_packs.hpp) for the graphics interfaces
// Full 3D draws with: SPIR-V for Vulkan and Metal shading language for
// Metal. A shader is compiled twice. First its source is compiled against
// the standard's interface alone, so that a name the standard does not
// define is refused at the shader's own line. Then it is compiled inside
// the stage the renderer draws units with, whose colour it is handed as
// `standard`. A build made without the compiler refuses every shader with
// one sentence, and draws as if none were installed.

#include "oa/present/shader_packs.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oa::present::shader_packs {

/// The binding of the unit block (`OaUnit`) in the fragment stage's uniform
/// set, after the scene's camera (0) and the shadows' block (1).
inline constexpr uint32_t unit_block_binding = 2;
/// The sampler of `oa_scene`, after the atlas's nearest (0) and filtered (1)
/// samplers and the frame's sun mask (2).
inline constexpr uint32_t scene_sampler_binding = 3;
/// Fragment uniform blocks and samplers a compiled unit stage declares.
inline constexpr uint32_t stage_uniform_blocks = 3;
inline constexpr uint32_t stage_samplers = 4;

/// A shader in each form a graphics interface takes.
struct Compiled {
    std::vector<uint32_t> spirv{}; ///< SPIR-V words for Vulkan 1.0
    std::string msl{};             ///< Metal shading language 2.1, entry `main0`
};

/// Whether this build carries the compiler. Without it every shader is
/// refused, and units draw as they do with no shader installed.
///
/// @return true when shaders can be compiled
[[nodiscard]] bool compiler_built() noexcept;

/// The text compiled to check a shader against the standard's interface:
/// the interface's declarations, then the shader's source as its own
/// numbered source string, then a main that calls `oa_unit_colour`.
///
/// @param shader the checked shader
/// @return the text, GLSL 4.50
[[nodiscard]] std::string interface_text(const Shader& shader);

/// The text compiled for the renderer: the standard unit stage, its `main`
/// renamed, then the interface, the shader's source, and a main that runs
/// the standard stage and hands its colour to `oa_unit_colour`.
///
/// @param shader the checked shader
/// @param standard_stage the renderer's own fragment stage, GLSL 4.50, whose
///     colour output is `out_colour` and whose varyings include `in_world`
/// @return the text
[[nodiscard]] std::string stage_text(const Shader& shader, std::string_view standard_stage);

/// Checks the compiled fragment against the unit interface before installation.
///
/// @param shader the source checked against its manifest
/// @param[out] error the source file and the compiler or resource error
/// @return true when compilation succeeded and every resource belongs to the interface
[[nodiscard]] bool check_unit_interface(const Shader& shader, std::string& error);

/// Compiles a checked shader for both graphics interfaces: against the
/// interface first, then inside the standard stage.
///
/// @param shader the checked shader
/// @param standard_stage the renderer's own fragment stage (stage_text)
/// @param[out] compiled both forms; cleared when it fails
/// @param[out] error `SOURCE:LINE: WHY` for a fault in the shader, or why
///     the build cannot compile it
/// @return true when both forms were made
[[nodiscard]] bool compile_unit_shader(
    const Shader& shader, std::string_view standard_stage, Compiled& compiled, std::string& error
);

} // namespace oa::present::shader_packs
