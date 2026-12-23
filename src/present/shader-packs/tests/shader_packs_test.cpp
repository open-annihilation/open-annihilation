// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// OAShaders: the two reference shaders read from their folders, one refusal
// of each kind with the line it names, the name macros, the unit block, the
// rule for several shaders, and both reference shaders compiled for Vulkan
// and Metal. The texts compiled are written to the folder named on the
// command line for the validator (validate_shaders.py).

#include "oa/present/shader_packs.hpp"
#include "oa/present/shader_packs/compile.hpp"
#include "oa/present/shader_packs/unit_shading.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <bit>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace shaders = oa::present::shader_packs;
namespace fs = std::filesystem;

std::vector<uint8_t> bytes_of(std::string_view text) {
    return {text.begin(), text.end()};
}

std::string read_text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

/// A manifest with every input listed, for the source checks.
shaders::Manifest open_manifest() {
    shaders::Manifest manifest;
    manifest.id = "probe";
    manifest.source = "probe.glsl";
    for (std::size_t input = 0; input < shaders::input_count; ++input)
        manifest.inputs |= shaders::input_bit(static_cast<shaders::Input>(input));
    return manifest;
}

/// The error check_source gives a source, or empty when it is accepted.
std::string source_error(std::string_view text, shaders::Manifest manifest = open_manifest()) {
    shaders::Shader shader;
    std::string error;
    if (shaders::check_source(manifest, bytes_of(text), shader, error))
        return {};
    return error;
}

void check_reference_shaders(const fs::path& validated) {
    shaders::Shader cloak;
    shaders::Shader flash;
    std::string error;
    OA_CHECK(
        shaders::load_shader_folder(fs::path(OA_EXAMPLE_SHADERS) / "predator-cloak", cloak, error)
    );
    OA_CHECK(error.empty());
    OA_CHECK(
        shaders::load_shader_folder(fs::path(OA_EXAMPLE_SHADERS) / "damage-flash", flash, error)
    );
    OA_CHECK(error.empty());
    OA_CHECK(cloak.manifest.id == "predator-cloak");
    OA_CHECK(cloak.manifest.draws == shaders::Draws::cloaked);
    OA_CHECK(
        cloak.manifest.inputs ==
        (shaders::input_bit(shaders::Input::world) | shaders::input_bit(shaders::Input::time) |
         shaders::input_bit(shaders::Input::screen) | shaders::input_bit(shaders::Input::scene))
    );
    OA_CHECK(flash.manifest.id == "damage-flash");
    OA_CHECK(flash.manifest.draws == shaders::Draws::damaged);
    OA_CHECK(flash.manifest.source == "damage-flash.glsl");

    const std::string standard = read_text(OA_STANDARD_UNIT_STAGE);
    OA_CHECK(!standard.empty());
    fs::create_directories(validated);
    for (const shaders::Shader* shader : {&cloak, &flash}) {
        const std::string id = shader->manifest.id;
        std::ofstream(validated / (id + ".interface.frag"), std::ios::binary)
            << shaders::interface_text(*shader);
        std::ofstream(validated / (id + ".stage.frag"), std::ios::binary)
            << shaders::stage_text(*shader, standard);
        shaders::Compiled compiled;
        const bool made = shaders::compile_unit_shader(*shader, standard, compiled, error);
        if (!shaders::compiler_built()) {
            OA_CHECK(!made);
            OA_CHECK(
                error ==
                shader->manifest.source + ": this build of the engine cannot compile shaders"
            );
            continue;
        }
        OA_CHECK(made);
        if (!made) {
            std::fprintf(stderr, "%s\n", error.c_str());
            continue;
        }
        constexpr uint32_t spirv_magic = 0x07230203U;
        OA_CHECK(!compiled.spirv.empty() && compiled.spirv.front() == spirv_magic);
        // Metal's form names its entry main0 and keeps the scene's sampler
        // and the unit block at their bindings, as SDL binds them.
        OA_CHECK(compiled.msl.find("main0") != std::string::npos);
        OA_CHECK(compiled.msl.find("[[buffer(2)]]") != std::string::npos);
        if (shader == &cloak)
            OA_CHECK(
                compiled.msl.find(
                    "oa_scene [[texture(" + std::to_string(shaders::scene_sampler_binding) + ")]]"
                ) != std::string::npos
            );
        // The standard stage's own samplers keep their bindings, the sun
        // mask's apart from the scene's.
        OA_CHECK(compiled.msl.find("sun_mask [[texture(2)]]") != std::string::npos);
        OA_CHECK(shaders::scene_sampler_binding != 2);
        std::ofstream spirv(validated / (id + ".spv"), std::ios::binary);
        spirv.write(
            reinterpret_cast<const char*>(compiled.spirv.data()),
            static_cast<std::streamsize>(compiled.spirv.size() * sizeof(uint32_t))
        );
    }

    if (shaders::compiler_built()) {
        // The folder reader must check what GLSL sees after line continuation.
        const fs::path folder = oa::test::make_scratch_directory("oa-shader-");
        fs::copy_file(
            fs::path(OA_EXAMPLE_SHADERS) / "damage-flash" / "oashader.yaml",
            folder / "oashader.yaml"
        );
        const std::string entry = "vec4 oa_unit_colour(vec4 standard) { return standard; }\n";
        std::ofstream(folder / "damage-flash.glsl", std::ios::binary)
            << "la\\\nyout(set=2,binding=4) uni\\\nform sampler2D extra_picture;\n"
            << entry;
        shaders::Shader refused;
        OA_CHECK(!shaders::load_shader_folder(folder, refused, error));
        OA_CHECK(error.find("extra_picture") != std::string::npos);
        OA_CHECK(refused.source.empty());
        fs::remove_all(folder);

        // Exercise the compiler independently of the source reader, including
        // an extra sampler at the very same binding as the scene.
        shaders::Compiled compiled;
        refused.manifest = open_manifest();
        for (const char* declaration : {
                 "layout(set=2,binding=3) uniform sampler2D extra;",
                 "layout(location=10) in vec2 extra;",
                 "layout(location=1) out vec4 extra;",
                 "layout(set=3,binding=4) uniform extra { float f; } data;",
                 "layout(set=3,binding=4) buffer extra { float f; } data;",
                 "layout(set=2,binding=4,rgba32f) uniform image2D extra;",
                 "layout(push_constant) uniform Parameters { float f; } extra;",
                 "layout(constant_id=1) const int extra = 1;",
             }) {
            error.clear();
            refused.source = std::string(declaration) + "\n" + entry;
            OA_CHECK(!shaders::compile_unit_shader(refused, standard, compiled, error));
            if (error.find("extra") == std::string::npos)
                std::fprintf(stderr, "%s gave %s\n", declaration, error.c_str());
            OA_CHECK(error.starts_with("probe.glsl:") && error.find("extra") != std::string::npos);
            OA_CHECK(compiled.spirv.empty() && compiled.msl.empty());
        }
        refused.source = "vec4 oa_unit_colour(vec4 c) { gl_FragDepth = 0.5; return c; }";
        OA_CHECK(!shaders::compile_unit_shader(refused, standard, compiled, error));
        OA_CHECK(error.find("gl_FragDepth") != std::string::npos);

        // Check the actual renderer stage too, even when the isolated
        // interface was clean.
        refused.source = entry;
        OA_CHECK(!shaders::compile_unit_shader(
            refused,
            standard + "\nlayout(set=2,binding=4) uniform sampler2D unexpected;\n",
            compiled,
            error
        ));
        OA_CHECK(error.find("unexpected") != std::string::npos);
    }

    // A shader that names what the interface does not hold is refused at
    // its own line by the compiler, and so is one whose name collides with
    // the engine's stage.
    if (shaders::compiler_built()) {
        shaders::Shader broken;
        shaders::Manifest manifest = open_manifest();
        manifest.source = "broken.glsl";
        OA_CHECK(
            shaders::check_source(
                manifest,
                bytes_of(
                    "// one\n// two\nvec4 oa_unit_colour(vec4 standard) {\n"
                    "    return standard * missing_value;\n}\n"
                ),
                broken,
                error
            )
        );
        shaders::Compiled compiled;
        OA_CHECK(!shaders::compile_unit_shader(broken, standard, compiled, error));
        OA_CHECK(error.starts_with("broken.glsl:4: "));
        OA_CHECK(error.find("missing_value") != std::string::npos);
        OA_CHECK(compiled.spirv.empty());
        OA_CHECK(
            shaders::check_source(
                manifest,
                bytes_of(
                    "vec4 atlas_colour(vec2 uv, vec2 grey) { return vec4(uv, grey); }\n"
                    "vec4 oa_unit_colour(vec4 standard) { return standard; }\n"
                ),
                broken,
                error
            )
        );
        OA_CHECK(!shaders::compile_unit_shader(broken, standard, compiled, error));
        OA_CHECK(error.starts_with("broken.glsl:1: "));
    }
}

void check_manifest_refusals() {
    const std::string good = "oashader: 1\nid: probe\nname: Probe\nversion: \"1.0\"\n"
                             "author:\n  name: Someone\nlicence: Mine.\nstage: unit\n"
                             "source: probe.glsl\n";
    shaders::Manifest manifest;
    std::string error;
    OA_CHECK(shaders::read_manifest(bytes_of(good), manifest, error));
    OA_CHECK(manifest.draws == shaders::Draws::all);
    OA_CHECK(manifest.inputs == 0);
    OA_CHECK(!shaders::read_manifest(bytes_of(good + "colour: red\n"), manifest, error));
    OA_CHECK(error == "oashader.yaml:10: colour: colour is not a key of oashader.yaml");
    OA_CHECK(!shaders::read_manifest(bytes_of(good + "draws: sometimes\n"), manifest, error));
    OA_CHECK(error == "oashader.yaml:10: draws: draws must be all, cloaked, damaged or unfinished");
    OA_CHECK(!shaders::read_manifest(bytes_of(good + "inputs: [health, mood]\n"), manifest, error));
    OA_CHECK(error == "oashader.yaml:10: inputs: 'mood' is not an input the standard defines");
    OA_CHECK(!shaders::read_manifest(
        bytes_of(
            "oashader: 1\nid: probe\nname: Probe\nversion: \"1.0\"\nauthor:\n  name: S\n"
            "licence: Mine.\nstage: unit\nsource: ../probe.glsl\n"
        ),
        manifest,
        error
    ));
    OA_CHECK(error.starts_with("oashader.yaml:9: source: "));
    OA_CHECK(!shaders::read_manifest(bytes_of("oashader: 1\nid: probe\n"), manifest, error));
    OA_CHECK(error.find("the key is required") != std::string::npos);
}

void check_source_refusals() {
    const std::string entry = "vec4 oa_unit_colour(vec4 standard) { return standard; }\n";
    OA_CHECK(source_error(entry).empty());
    OA_CHECK(
        source_error("#version 450\n" + entry) ==
        "probe.glsl:1: #version is not allowed: the engine writes the version and every "
        "directive but #define, #undef and the #if family"
    );
    OA_CHECK(
        source_error("// a\nlayout(location = 1) out vec4 extra;\n" + entry) ==
        "probe.glsl:2: 'layout' is not allowed: the engine declares every input and output"
    );
    OA_CHECK(
        source_error("\n\nout vec4 extra;\n" + entry) ==
        "probe.glsl:3: 'out' declares an input or output of the stage, which the engine "
        "declares"
    );
    OA_CHECK(
        source_error("// ## in a comment\n#define QUALIFIER lay ## out\n" + entry) ==
        "probe.glsl:2: ## cannot join words in a shader"
    );
    OA_CHECK(
        source_error("\n/* ## */\n#define STORAGE uni##form\n" + entry) ==
        "probe.glsl:3: ## cannot join words in a shader"
    );
    shaders::Manifest no_inputs;
    no_inputs.source = "probe.glsl";
    OA_CHECK(
        source_error("#define INPUT o ## a_health\n" + entry, no_inputs) ==
        "probe.glsl:1: ## cannot join words in a shader"
    );
    // A function's own parameter qualifiers are its business.
    OA_CHECK(source_error("float twice(in float value) { return value * 2.0; }\n" + entry).empty());
    OA_CHECK(
        source_error(entry + "float depth() { return gl_FragDepth; }\n") ==
        "probe.glsl:2: 'gl_FragDepth' is not allowed: a shader reads gl_FragCoord and "
        "gl_FrontFacing alone"
    );
    OA_CHECK(
        source_error(entry + "float x() { return oa_secret; }\n") ==
        "probe.glsl:2: 'oa_secret' is not a name the standard defines"
    );
    shaders::Manifest unlisted = open_manifest();
    unlisted.inputs &= ~shaders::input_bit(shaders::Input::health);
    OA_CHECK(
        source_error(entry + "float h() { return oa_health; }\n", unlisted) ==
        "probe.glsl:2: 'oa_health' reads the input health, which inputs does not list"
    );
    OA_CHECK(
        source_error("float x() { return 1.0; }\n") ==
        "probe.glsl:1: the source does not define oa_unit_colour"
    );
    OA_CHECK(
        source_error("// caf\xc3\xa9\n" + entry) ==
        "probe.glsl:1: a comment holds a byte that is not printable ASCII"
    );
    OA_CHECK(
        source_error(entry + "/* open\n") ==
        "probe.glsl:2: a comment that starts here is not closed"
    );
    OA_CHECK(source_error(entry + "uint x() { return OA_NAME(arm com); }\n")
                 .starts_with("probe.glsl:2: OA_NAME takes"));
    std::string many = entry + "uint all_tags() { return 0u";
    for (int tag = 0; tag <= static_cast<int>(shaders::most_tags); ++tag)
        many += " | OA_TAG(t" + std::to_string(tag) + ")";
    many += "; }\n";
    OA_CHECK(source_error(many) == "probe.glsl:2: OA_TAG names more than 32 tags");
}

void check_name_macros() {
    // FNV-1a's published values for its 32-bit hash.
    OA_CHECK(shaders::name_number("a") == 0xe40c292cU);
    OA_CHECK(shaders::name_number("foobar") == 0xbf9cf968U);
    OA_CHECK(shaders::name_number("FooBar") == 0xbf9cf968U);
    shaders::Shader shader;
    std::string error;
    OA_CHECK(
        shaders::check_source(
            open_manifest(),
            bytes_of(
                "bool armed() { return oa_unit_name == OA_NAME(FooBar) &&\n"
                "    (oa_tags & (OA_TAG(Kbot) | OA_TAG( ship ) | OA_TAG(kbot))) != 0u; }\n"
                "vec4 oa_unit_colour(vec4 standard) { return standard; }\n"
            ),
            shader,
            error
        )
    );
    OA_CHECK(shader.source.find("oa_unit_name == 0xBF9CF968u &&\n") != std::string::npos);
    OA_CHECK(shader.source.find("(0x00000001u | 0x00000002u | 0x00000001u)") != std::string::npos);
    OA_CHECK((shader.tags == std::vector<std::string>{"kbot", "ship"}));
}

void check_unit_block() {
    shaders::UnitInputs inputs;
    inputs.health = 0.5F;
    inputs.build = 1.0F;
    inputs.damage = 0.25F;
    inputs.time = 2.0F;
    inputs.cloaked = true;
    inputs.veterancy = 3;
    inputs.team_colour = {1.0F, 0.0F, 0.5F};
    inputs.side = 11;
    inputs.unit_name = 12;
    inputs.tags = 5;
    const shaders::UnitBlock block = shaders::unit_block(inputs);
    OA_CHECK(block[0] == std::bit_cast<uint32_t>(1.0F));
    OA_CHECK(block[2] == std::bit_cast<uint32_t>(0.5F));
    OA_CHECK(block[3] == std::bit_cast<uint32_t>(1.0F));
    OA_CHECK(block[4] == std::bit_cast<uint32_t>(0.5F));
    OA_CHECK(block[5] == std::bit_cast<uint32_t>(1.0F));
    OA_CHECK(block[6] == std::bit_cast<uint32_t>(0.25F));
    OA_CHECK(block[7] == std::bit_cast<uint32_t>(2.0F));
    OA_CHECK(block[8] == 1);
    OA_CHECK(block[9] == 3);
    OA_CHECK(block[10] == 11);
    OA_CHECK(block[11] == 12);
    OA_CHECK(block[12] == 5);
    OA_CHECK(block[15] == 0);
}

uint32_t level_of_kills(const void* context, uint16_t type_index, uint16_t kills) {
    const auto per_level = *static_cast<const uint32_t*>(context);
    return type_index == 2 ? kills / per_level : 0;
}

shaders::InstalledShader installed(
    std::string pack,
    int32_t priority,
    uint32_t order,
    shaders::Draws draws,
    std::vector<std::string> tags = {}
) {
    shaders::InstalledShader entry;
    entry.pack_id = std::move(pack);
    entry.priority = priority;
    entry.order = order;
    entry.shader.manifest.id = entry.pack_id + "-shader";
    entry.shader.manifest.draws = draws;
    entry.shader.tags = std::move(tags);
    return entry;
}

void check_unit_shading() {
    shaders::UnitShading shading;
    shading.set_shaders({
        installed("low", 0, 1, shaders::Draws::all),
        installed("cloak-early", 5, 2, shaders::Draws::cloaked, {"kbot"}),
        installed("cloak-late", 5, 3, shaders::Draws::cloaked),
    });
    // Highest priority first; equal priorities, the later install first.
    OA_CHECK(shading.shaders()[0].pack_id == "cloak-late");
    OA_CHECK(shading.shaders()[1].pack_id == "cloak-early");
    OA_CHECK(shading.shaders()[2].pack_id == "low");
    std::vector<shaders::TypeFacts> facts(3);
    facts[2] = {shaders::name_number("arm"), shaders::name_number("armpw"), 500};
    // Type 2 holds shader 1's tag (kbot).
    std::vector<uint32_t> tags(3 * 3, 0);
    tags[2 * 3 + 1] = 1;
    const uint32_t per_level = 5;
    shading.set_types(facts, tags, level_of_kills, &per_level);

    shaders::UnitState unit;
    unit.type_index = 2;
    unit.health = 125;
    unit.build_remaining = 0.25F;
    unit.damage_countdown = 0x78;
    unit.kills = 11;
    unit.cloaked = true;
    const shaders::UnitInputs inputs = shading.inputs(unit, 1, {255, 0, 51}, 90);
    OA_CHECK(inputs.health == 0.25F);
    OA_CHECK(inputs.build == 0.75F);
    OA_CHECK(inputs.damage == 0.5F);
    OA_CHECK(inputs.time == 3.0F);
    OA_CHECK(inputs.cloaked);
    OA_CHECK(inputs.veterancy == 2);
    OA_CHECK(
        inputs.team_colour[0] == 1.0F && inputs.team_colour[1] == 0.0F &&
        inputs.team_colour[2] == 0.2F
    );
    OA_CHECK(inputs.side == shaders::name_number("ARM"));
    OA_CHECK(inputs.unit_name == shaders::name_number("ARMPW"));
    OA_CHECK(inputs.tags == 1);
    OA_CHECK(shading.inputs(unit, 0, {}, 0).tags == 0);

    // A game whose units carry their own level gives that one.
    unit.veterancy = 7;
    OA_CHECK(shading.inputs(unit, 1, {}, 0).veterancy == 7);
    unit.veterancy.reset();
    // The same types, as a game describes them.
    shaders::TypeSource source;
    source.context = &facts;
    source.count = 3;
    source.facts = [](const void* context, uint32_t type) {
        return (*static_cast<const std::vector<shaders::TypeFacts>*>(context))[type];
    };
    source.tagged = [](const void*, uint32_t type, const char* tag) {
        return type == 2 && std::string(tag) == "kbot";
    };
    shading.set_types({}, {}, nullptr, nullptr);
    OA_CHECK(shading.inputs(unit, 1, {}, 0).tags == 0);
    shading.read_types(source, level_of_kills, &per_level);
    const shaders::UnitInputs read = shading.inputs(unit, 1, {}, 90);
    OA_CHECK(read.health == 0.25F && read.side == inputs.side && read.tags == 1);
    OA_CHECK(read.unit_name == inputs.unit_name && read.veterancy == 2);
    OA_CHECK(shading.inputs(unit, 0, {}, 0).tags == 0);

    // Nothing is chosen until the renderer has compiled a shader.
    OA_CHECK(!shading.choose(unit, {}, 0));
    shading.set_state(2, shaders::ShaderState::ready);
    auto choice = shading.choose(unit, {}, 0);
    OA_CHECK(choice && choice->shader == 2);
    shading.set_state(1, shaders::ShaderState::ready);
    choice = shading.choose(unit, {}, 0);
    OA_CHECK(choice && choice->shader == 1);
    OA_CHECK(choice && choice->block[12] == 1);
    shading.set_state(0, shaders::ShaderState::failed);
    OA_CHECK(shading.choose(unit, {}, 0)->shader == 1);
    // An uncloaked unit falls through the cloak shaders to the one that
    // draws every unit.
    unit.cloaked = false;
    OA_CHECK(shading.choose(unit, {}, 0)->shader == 2);
    OA_CHECK(shading.draws(unit));

    OA_CHECK(!shaders::drawn_by_pack_shader(unit));
    shaders::bind_unit_shading(&shading);
    OA_CHECK(shaders::drawn_by_pack_shader(unit));
    shaders::bind_unit_shading(nullptr);

    shaders::UnitInputs fresh;
    fresh.build = 1.0F;
    OA_CHECK(!shaders::draws_unit(shaders::Draws::damaged, fresh));
    OA_CHECK(!shaders::draws_unit(shaders::Draws::unfinished, fresh));
    fresh.build = 0.5F;
    OA_CHECK(shaders::draws_unit(shaders::Draws::unfinished, fresh));
}

} // namespace

int main(int argc, char** argv) {
    const fs::path validated =
        argc > 1 ? fs::path(argv[1]) : fs::temp_directory_path() / "oa-shaders";
    std::error_code ignored;
    fs::remove_all(validated, ignored);
    check_manifest_refusals();
    check_source_refusals();
    check_name_macros();
    check_unit_block();
    check_unit_shading();
    check_reference_shaders(validated);
    return oa::test::check_exit_status();
}
