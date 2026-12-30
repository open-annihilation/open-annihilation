// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Compiles a checked shader: GLSL 4.50 to SPIR-V for Vulkan 1.0, then the
// SPIR-V to Metal shading language 2.1, each resource at its binding's
// index as SDL binds them. The interface the standard defines is written
// here, once, for both compiles.

#include "oa/present/shader_packs/compile.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#if defined(OA_SHADER_COMPILER)
#include <glslang/Include/glslang_c_interface.h>
#include <glslang/Public/resource_limits_c.h>
#include <spirv_cross/spirv_cross_c.h>

#include <array>
#include <memory>
#include <mutex>
#endif

namespace oa::present::shader_packs {
namespace {

/// The source-string numbers the compiler names in its messages: the
/// engine's stage, the shader's own source, and the engine's main.
constexpr int engine_string = 0;
constexpr int shader_string = 1;
constexpr int main_string = 2;

/// The interface: the scene behind the unit, the unit's block, and the
/// names a shader reads, which take_inputs fills before oa_unit_colour runs.
constexpr std::string_view interface_declarations = R"(
layout(set = 2, binding = 3) uniform sampler2D oa_scene;
layout(set = 3, binding = 2, std140) uniform OaUnit {
    vec4 team_colour;
    float health;
    float build;
    float damage;
    float time;
    uint cloaked;
    uint veterancy;
    uint side;
    uint unit_name;
    uint tags;
    uint spare_first;
    uint spare_second;
    uint spare_third;
} oa_unit_block;
float oa_health;
float oa_build;
float oa_damage;
float oa_time;
bool oa_cloaked;
uint oa_veterancy;
vec3 oa_team_colour;
uint oa_side;
uint oa_unit_name;
uint oa_tags;
vec3 oa_world;
vec2 oa_screen;
vec2 oa_texel;
vec4 oa_unit_colour(vec4 standard);
void oa_take_inputs(vec3 world) {
    oa_health = oa_unit_block.health;
    oa_build = oa_unit_block.build;
    oa_damage = oa_unit_block.damage;
    oa_time = oa_unit_block.time;
    oa_cloaked = oa_unit_block.cloaked != 0u;
    oa_veterancy = oa_unit_block.veterancy;
    oa_team_colour = oa_unit_block.team_colour.rgb;
    oa_side = oa_unit_block.side;
    oa_unit_name = oa_unit_block.unit_name;
    oa_tags = oa_unit_block.tags;
    oa_world = world;
    oa_texel = vec2(1.0) / vec2(textureSize(oa_scene, 0));
    oa_screen = gl_FragCoord.xy * oa_texel;
}
)";

/// The shader's own source, numbered from its first line.
std::string numbered_source(const Shader& shader) {
    return "#line 1 " + std::to_string(shader_string) + "\n" + shader.source + "\n#line 1 " +
           std::to_string(main_string) + "\n";
}

#if defined(OA_SHADER_COMPILER)

/// Turns the compiler's first error into `SOURCE:LINE: WHY`.
///
/// @param log the compiler's messages, `ERROR: STRING:LINE: WHY` a line
/// @param source the shader's source file name
/// @return the line, or the log's first line when none reads that way
std::string first_error(std::string_view log, std::string_view source) {
    std::size_t start = 0;
    while (start < log.size()) {
        std::size_t end = log.find('\n', start);
        if (end == std::string_view::npos)
            end = log.size();
        std::string_view line = log.substr(start, end - start);
        start = end + 1;
        constexpr std::string_view marker = "ERROR: ";
        if (!line.starts_with(marker))
            continue;
        line.remove_prefix(marker.size());
        const std::size_t first_colon = line.find(':');
        const std::size_t second_colon =
            first_colon == std::string_view::npos ? first_colon : line.find(':', first_colon + 1);
        if (second_colon == std::string_view::npos)
            return std::string(source) + ":1: " + std::string(line);
        const std::string_view string_number = line.substr(0, first_colon);
        const std::string_view line_number =
            line.substr(first_colon + 1, second_colon - first_colon - 1);
        std::string_view why = line.substr(second_colon + 1);
        while (!why.empty() && why.front() == ' ')
            why.remove_prefix(1);
        if (string_number == std::to_string(shader_string))
            return std::string(source) + ":" + std::string(line_number) + ": " + std::string(why);
        // A fault outside the shader's own text: its names collide with the
        // engine's stage, or a macro of its own reached the engine's main.
        return std::string(source) + ": the engine's stage does not compile with it (" +
               (string_number == std::to_string(engine_string) ? "stage" : "main") + " line " +
               std::string(line_number) + "): " + std::string(why);
    }
    const std::size_t end = log.find('\n');
    return std::string(source) + ": " + std::string(log.substr(0, end));
}

/// Starts the compiler once for the process.
void start_compiler() {
    static std::once_flag started;
    std::call_once(started, [] { glslang_initialize_process(); });
}

/// Compiles GLSL 4.50 fragment text to SPIR-V for Vulkan 1.0.
bool to_spirv(
    std::string_view text, std::string_view source, std::vector<uint32_t>& words, std::string& error
) {
    start_compiler();
    const std::string held(text);
    glslang_input_t input{};
    input.language = GLSLANG_SOURCE_GLSL;
    input.stage = GLSLANG_STAGE_FRAGMENT;
    input.client = GLSLANG_CLIENT_VULKAN;
    input.client_version = GLSLANG_TARGET_VULKAN_1_0;
    input.target_language = GLSLANG_TARGET_SPV;
    input.target_language_version = GLSLANG_TARGET_SPV_1_0;
    input.code = held.c_str();
    constexpr int glsl_version = 450;
    input.default_version = glsl_version;
    input.default_profile = GLSLANG_CORE_PROFILE;
    input.force_default_version_and_profile = 0;
    input.forward_compatible = 0;
    input.messages =
        static_cast<glslang_messages_t>(GLSLANG_MSG_SPV_RULES_BIT | GLSLANG_MSG_VULKAN_RULES_BIT);
    input.resource = glslang_default_resource();
    const std::unique_ptr<glslang_shader_t, void (*)(glslang_shader_t*)> stage(
        glslang_shader_create(&input), glslang_shader_delete
    );
    if (!stage) {
        error = std::string(source) + ": the compiler could not start";
        return false;
    }
    if (glslang_shader_preprocess(stage.get(), &input) == 0 ||
        glslang_shader_parse(stage.get(), &input) == 0) {
        error = first_error(glslang_shader_get_info_log(stage.get()), source);
        return false;
    }
    const std::unique_ptr<glslang_program_t, void (*)(glslang_program_t*)> program(
        glslang_program_create(), glslang_program_delete
    );
    glslang_program_add_shader(program.get(), stage.get());
    if (glslang_program_link(program.get(), input.messages) == 0) {
        error = first_error(glslang_program_get_info_log(program.get()), source);
        return false;
    }
    glslang_program_SPIRV_generate(program.get(), input.stage);
    words.resize(glslang_program_SPIRV_get_size(program.get()));
    glslang_program_SPIRV_get(program.get(), words.data());
    if (words.empty()) {
        error = std::string(source) + ": the compiler made no SPIR-V";
        return false;
    }
    return true;
}

/// Matches a resource to the declarations ahead of the pack source. The
/// renderer adds its own inputs only in the second compilation.
bool stage_resource(
    spvc_compiler compiler,
    spvc_resource_type kind,
    const spvc_reflected_resource& resource,
    bool renderer
) {
    const std::string_view name = resource.name;
    const auto matches = [&](SpvDecoration decoration, unsigned value) {
        return spvc_compiler_has_decoration(compiler, resource.id, decoration) &&
               spvc_compiler_get_decoration(compiler, resource.id, decoration) == value;
    };
    constexpr unsigned sampler_set = 2;
    constexpr unsigned uniform_set = 3;
    constexpr std::array<std::string_view, 10> inputs{
        "in_uv",
        "in_attenuation",
        "in_emission",
        "in_terrain",
        "in_terrain_fog",
        "in_world",
        "in_modulation",
        "in_model_flags",
        "in_water_art",
        "in_sun_sample"
    };
    constexpr std::array<std::string_view, scene_sampler_binding> samplers{
        "atlas_nearest", "atlas_linear", "sun_mask"
    };
    switch (kind) {
    case SPVC_RESOURCE_TYPE_STAGE_OUTPUT:
        return name == (renderer ? "out_colour" : "oa_checked_colour") &&
               matches(SpvDecorationLocation, 0);
    case SPVC_RESOURCE_TYPE_STAGE_INPUT:
        if (renderer)
            for (unsigned i = 0; i < inputs.size(); ++i)
                if (name == inputs[i] && matches(SpvDecorationLocation, i))
                    return true;
        return false;
    case SPVC_RESOURCE_TYPE_UNIFORM_BUFFER:
        return matches(SpvDecorationDescriptorSet, uniform_set) &&
               ((name == "OaUnit" && matches(SpvDecorationBinding, unit_block_binding)) ||
                (renderer && name == "Camera" && matches(SpvDecorationBinding, 0)));
    case SPVC_RESOURCE_TYPE_SAMPLED_IMAGE:
        if (!matches(SpvDecorationDescriptorSet, sampler_set))
            return false;
        if (renderer)
            for (unsigned i = 0; i < samplers.size(); ++i)
                if (name == samplers[i] && matches(SpvDecorationBinding, i))
                    return true;
        return name == "oa_scene" && matches(SpvDecorationBinding, scene_sampler_binding);
    default:
        return false;
    }
}

/// Checks all declarations, even those the shader does not use.
bool check_resources(
    spvc_compiler compiler, bool renderer, std::string_view source, std::string& error
) {
    spvc_resources resources = nullptr;
    const auto failed = [&] {
        error = std::string(source) + ": cannot read the shader's resources";
        return false;
    };
    const auto refuse = [&](const char* name) {
        error =
            std::string(source) + ": resource '" + name + "' is outside the unit shader interface";
        return false;
    };
    if (spvc_compiler_create_shader_resources(compiler, &resources) != SPVC_SUCCESS)
        return failed();
    for (auto kind :
         {SPVC_RESOURCE_TYPE_UNIFORM_BUFFER,
          SPVC_RESOURCE_TYPE_STORAGE_BUFFER,
          SPVC_RESOURCE_TYPE_STAGE_INPUT,
          SPVC_RESOURCE_TYPE_STAGE_OUTPUT,
          SPVC_RESOURCE_TYPE_SUBPASS_INPUT,
          SPVC_RESOURCE_TYPE_STORAGE_IMAGE,
          SPVC_RESOURCE_TYPE_SAMPLED_IMAGE,
          SPVC_RESOURCE_TYPE_ATOMIC_COUNTER,
          SPVC_RESOURCE_TYPE_PUSH_CONSTANT,
          SPVC_RESOURCE_TYPE_SEPARATE_IMAGE,
          SPVC_RESOURCE_TYPE_SEPARATE_SAMPLERS,
          SPVC_RESOURCE_TYPE_ACCELERATION_STRUCTURE}) {
        const spvc_reflected_resource* list = nullptr;
        std::size_t count = 0;
        if (spvc_resources_get_resource_list_for_type(resources, kind, &list, &count) !=
            SPVC_SUCCESS)
            return failed();
        for (std::size_t i = 0; i < count; ++i)
            if (!stage_resource(compiler, kind, list[i], renderer))
                return refuse(list[i].name);
    }
    for (auto kind :
         {SPVC_BUILTIN_RESOURCE_TYPE_STAGE_INPUT, SPVC_BUILTIN_RESOURCE_TYPE_STAGE_OUTPUT}) {
        const spvc_reflected_builtin_resource* list = nullptr;
        std::size_t count = 0;
        if (spvc_resources_get_builtin_resource_list_for_type(resources, kind, &list, &count) !=
            SPVC_SUCCESS)
            return failed();
        for (std::size_t i = 0; i < count; ++i) {
            const auto builtin = list[i].builtin;
            if (kind == SPVC_BUILTIN_RESOURCE_TYPE_STAGE_INPUT &&
                (builtin == SpvBuiltInFragCoord || builtin == SpvBuiltInFrontFacing))
                continue;
            if (renderer && builtin == SpvBuiltInSampleMask)
                continue;
            return refuse(list[i].resource.name);
        }
    }
    const spvc_specialization_constant* constants = nullptr;
    std::size_t count = 0;
    if (spvc_compiler_get_specialization_constants(compiler, &constants, &count) != SPVC_SUCCESS)
        return failed();
    if (count != 0)
        return refuse(spvc_compiler_get_name(compiler, constants[0].id));
    return true;
}

/// Reflects the isolated interface or the renderer stage. Only the latter
/// needs Metal text, made with the same compiler that checked its bindings.
bool inspect_spirv(
    const std::vector<uint32_t>& words,
    std::string_view source,
    std::string* msl,
    std::string& error
) {
    spvc_context context = nullptr;
    if (spvc_context_create(&context) != SPVC_SUCCESS) {
        error = std::string(source) + ": SPIRV-Cross could not start";
        return false;
    }
    const std::unique_ptr<spvc_context_s, void (*)(spvc_context)> held(
        context, spvc_context_destroy
    );
    spvc_parsed_ir parsed = nullptr;
    spvc_compiler compiler = nullptr;
    const auto backend = msl ? SPVC_BACKEND_MSL : SPVC_BACKEND_NONE;
    if (spvc_context_parse_spirv(context, words.data(), words.size(), &parsed) != SPVC_SUCCESS ||
        spvc_context_create_compiler(
            context, backend, parsed, SPVC_CAPTURE_MODE_TAKE_OWNERSHIP, &compiler
        ) != SPVC_SUCCESS) {
        error = std::string(source) +
                ": cannot read SPIR-V: " + spvc_context_get_last_error_string(context);
        return false;
    }
    if (!check_resources(compiler, msl != nullptr, source, error))
        return false;
    if (!msl)
        return true;
    spvc_compiler_options options = nullptr;
    const char* written = nullptr;
    constexpr unsigned msl_major = 2;
    constexpr unsigned msl_minor = 1;
    const bool made = spvc_compiler_create_compiler_options(compiler, &options) == SPVC_SUCCESS &&
                      spvc_compiler_options_set_uint(
                          options,
                          SPVC_COMPILER_OPTION_MSL_VERSION,
                          SPVC_MAKE_MSL_VERSION(msl_major, msl_minor, 0)
                      ) == SPVC_SUCCESS &&
                      spvc_compiler_options_set_bool(
                          options, SPVC_COMPILER_OPTION_MSL_ENABLE_DECORATION_BINDING, SPVC_TRUE
                      ) == SPVC_SUCCESS &&
                      spvc_compiler_install_compiler_options(compiler, options) == SPVC_SUCCESS &&
                      spvc_compiler_compile(compiler, &written) == SPVC_SUCCESS &&
                      written != nullptr;
    if (!made) {
        error = std::string(source) +
                ": the Metal writer refused it: " + spvc_context_get_last_error_string(context);
        return false;
    }
    *msl = written;
    return true;
}

#endif

} // namespace

bool compiler_built() noexcept {
#if defined(OA_SHADER_COMPILER)
    return true;
#else
    return false;
#endif
}

std::string interface_text(const Shader& shader) {
    std::string text = "#version 450\n";
    text += interface_declarations;
    text += numbered_source(shader);
    text += "layout(location = 0) out vec4 oa_checked_colour;\n"
            "void main() {\n"
            "    oa_take_inputs(vec3(0.0));\n"
            "    oa_checked_colour = oa_unit_colour(vec4(0.0));\n"
            "}\n";
    return text;
}

std::string stage_text(const Shader& shader, std::string_view standard_stage) {
    // The standard stage's own version line goes; the text keeps its lines,
    // numbered from where they stood.
    std::string text = "#version 450\n#define main oa_standard_main\n#line 1 " +
                       std::to_string(engine_string) + "\n";
    std::size_t start = 0;
    while (start < standard_stage.size()) {
        std::size_t end = standard_stage.find('\n', start);
        if (end == std::string_view::npos)
            end = standard_stage.size();
        const std::string_view line = standard_stage.substr(start, end - start);
        if (line.starts_with("#version"))
            text += "\n";
        else
            text.append(line).push_back('\n');
        start = end + 1;
    }
    text += "#undef main\n";
    text += interface_declarations;
    text += numbered_source(shader);
    text += "void main() {\n"
            "    oa_take_inputs(in_world);\n"
            "    oa_standard_main();\n"
            "    out_colour = oa_unit_colour(out_colour);\n"
            "}\n";
    return text;
}

bool check_unit_interface(const Shader& shader, std::string& error) {
#if defined(OA_SHADER_COMPILER)
    std::vector<uint32_t> checked;
    const std::string& source = shader.manifest.source;
    return to_spirv(interface_text(shader), source, checked, error) &&
           inspect_spirv(checked, source, nullptr, error);
#else
    error = shader.manifest.source + ": this build of the engine cannot compile shaders";
    return false;
#endif
}

bool compile_unit_shader(
    const Shader& shader, std::string_view standard_stage, Compiled& compiled, std::string& error
) {
    compiled = {};
#if defined(OA_SHADER_COMPILER)
    if (!check_unit_interface(shader, error))
        return false;
    const std::string& source = shader.manifest.source;
    Compiled made;
    if (!to_spirv(stage_text(shader, standard_stage), source, made.spirv, error) ||
        !inspect_spirv(made.spirv, source, &made.msl, error))
        return false;
    compiled = std::move(made);
    return true;
#else
    static_cast<void>(standard_stage);
    return check_unit_interface(shader, error);
#endif
}

} // namespace oa::present::shader_packs
