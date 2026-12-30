// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A graphics pack manifest: the example pack, a document that sets every
// optional field, a key the standard does not name, and the archive-path rules.

#include "oa/formats/graphics_pack.hpp"
#include "oa/formats/graphics_pack/model_surfaces.hpp"

#include "oa/data/languages/language_pack.hpp"
#include "oa/data/map_pack/manifest.hpp"
#include "oa/data/mod_profile.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace pack = oa::formats::graphics_pack;

namespace {

/// Views a text's bytes.
///
/// @param text the text
/// @return its bytes
std::span<const uint8_t> as_bytes(std::string_view text) {
    return {reinterpret_cast<const uint8_t*>(text.data()), text.size()};
}

/// Reads a whole file.
///
/// @param path the file
/// @param[out] bytes the bytes
/// @return true when the file was read
bool read_file(const std::string& path, std::vector<uint8_t>& bytes) {
    std::ifstream input(path, std::ios::binary);
    if (!input.is_open())
        return false;
    input.seekg(0, std::ios::end);
    const std::streamoff size = input.tellg();
    if (size < 0)
        return false;
    input.seekg(0);
    bytes.resize(static_cast<std::size_t>(size));
    if (size == 0)
        return true;
    input.read(reinterpret_cast<char*>(bytes.data()), size);
    return static_cast<bool>(input);
}

/// The smallest manifest the reader accepts.
constexpr std::string_view kSmall = R"(oagfx: 1
id: example-units
name: Example units
version: "1.0"
author:
  name: The Open Annihilation Authors
licence: Original work.
)";

/// A manifest that sets every optional field the standard names.
constexpr std::string_view kFull = R"(oagfx: 1
id: example-units
name: Example units
version: "1.0"
author:
  name: The Open Annihilation Authors
  email: dev@example.com
description: Every field.
priority: 10
supportedGames: [kingdoms]
licence: Original work.
requires:
  engine: ">= 0.0.0"
homepage: https://example.com/pack
tags: [units]
assets:
  - original: textures/armcom.rgba
    file: textures/armcom.rgba
    role: texture
    format: rgba16
    width: 2
    height: 2
    frame: 3
    team: 1
  - original: objects3d/armcom.3do
    file: objects3d/armcom.glb
    role: model
materials:
  - original: textures/armcom.rgba
    base: textures/armcom.rgba
    normal: textures/armcom-normal.rgba
    roughness: textures/armcom-rough.rgba
    emissive: textures/armcom-glow.rgba
    team-colour: textures/armcom-team.rgba
    base-colour: [10, 20, 30, 40]
    roughness-factor: 0.25
    metallic: 1
    emissive-strength: 16
    tiling: 2
    blend: additive
    two-sided: true
    format: r8
    frames: 4
    team-range:
      first: 16
      count: 16
    map-role:
      base: data
      normal: colour
      roughness: colour
      emissive: data
      team-colour: data
shaders:
  - shaders/glow
)";

/// `textures\Logo.PCX` is the stored path `textures/logo.pcx`. The extension stays.
void test_archive_names() {
    std::string stored;
    OA_CHECK(pack::canonical_archive_name("textures\\Logo.PCX", stored));
    OA_CHECK(stored == "textures/logo.pcx");
    OA_CHECK(pack::archive_names_equal("textures\\Logo.PCX", "textures/logo.pcx"));
    OA_CHECK(!pack::archive_names_equal("textures\\logo", "textures/logo.pcx"));
    OA_CHECK(!pack::archive_names_equal("textures//logo.pcx", "textures/logo.pcx"));
    OA_CHECK(!pack::archive_names_equal("/textures/logo.pcx", "textures/logo.pcx"));
    OA_CHECK(!pack::canonical_archive_name("textures//logo.pcx", stored));
    OA_CHECK(pack::canonical_archive_name("/textures/logo.pcx", stored));
    OA_CHECK(stored == "textures/logo.pcx");
    OA_CHECK(
        pack::archive_name_hash("textures\\Logo.PCX") ==
        pack::archive_name_hash("textures/logo.pcx")
    );
}

/// A backslash in an original is not stored form, so the reader refuses it.
void test_a_backslash_is_not_stored_form() {
    const std::string text = std::string{kSmall} + "assets:\n"
                                                   "  - original: textures\\logo.pcx\n"
                                                   "    file: textures/logo.pcx\n"
                                                   "    role: texture\n"
                                                   "    width: 1\n"
                                                   "    height: 1\n";
    pack::Manifest manifest;
    manifest.id = "keep";
    std::vector<pack::Problem> problems;
    OA_CHECK(!pack::read_manifest(as_bytes(text), manifest, problems));
    OA_CHECK(manifest.id == "keep");
    OA_CHECK(!problems.empty());
    bool saw_original = false;
    for (const pack::Problem& problem : problems) {
        if (problem.key.find("original") != std::string::npos)
            saw_original = true;
    }
    OA_CHECK(saw_original);
}

/// A key the standard does not name is refused, and the manifest is unchanged.
void test_an_unknown_key_is_refused() {
    const std::string text = std::string{kSmall} + "brand: no\n";
    pack::Manifest manifest;
    manifest.id = "keep";
    std::vector<pack::Problem> problems;
    OA_CHECK(!pack::read_manifest(as_bytes(text), manifest, problems));
    OA_CHECK(manifest.id == "keep");
    OA_CHECK(problems.size() == 1);
    if (!problems.empty()) {
        OA_CHECK(problems[0].key == "brand");
        const std::string line = pack::describe(problems[0]);
        OA_CHECK(line.find("oagfx.yaml:") == 0);
        OA_CHECK(line.find("brand") != std::string::npos);
    }
}

/// Every optional field comes back as written.
void test_every_field() {
    pack::Manifest manifest;
    std::vector<pack::Problem> problems;
    OA_CHECK(pack::read_manifest(as_bytes(kFull), manifest, problems));
    for (const pack::Problem& problem : problems)
        std::fprintf(stderr, "%s\n", pack::describe(problem).c_str());
    OA_CHECK(manifest.id == "example-units");
    OA_CHECK(manifest.name == "Example units");
    OA_CHECK(manifest.version.major == 1);
    OA_CHECK(manifest.version.minor == 0);
    OA_CHECK(manifest.version.parts == 2);
    OA_CHECK(manifest.author.name == "The Open Annihilation Authors");
    OA_CHECK(manifest.author.email == "dev@example.com");
    OA_CHECK(manifest.description == "Every field.");
    OA_CHECK(manifest.priority == 10);
    OA_CHECK(manifest.supported_games == std::vector<std::string>{"kingdoms"});
    OA_CHECK(manifest.licence == "Original work.");
    OA_CHECK(manifest.requires_engine == ">= 0.0.0");
    OA_CHECK(manifest.homepage == "https://example.com/pack");
    OA_CHECK(manifest.tags.size() == 1);
    OA_CHECK(manifest.shaders == std::vector<std::string>{"shaders/glow"});
    OA_CHECK(manifest.assets.size() == 2);
    if (manifest.assets.size() == 2) {
        OA_CHECK(manifest.assets[0].role == pack::AssetRole::texture);
        OA_CHECK(manifest.assets[0].format == pack::PixelFormat::rgba16);
        OA_CHECK(manifest.assets[0].width == 2);
        OA_CHECK(manifest.assets[0].height == 2);
        OA_CHECK(manifest.assets[0].frame == 3);
        OA_CHECK(manifest.assets[0].team == 1);
        OA_CHECK(manifest.assets[1].role == pack::AssetRole::model);
        OA_CHECK(manifest.assets[1].frame == -1);
    }
    OA_CHECK(manifest.materials.size() == 1);
    OA_CHECK(manifest.suns.empty());
    OA_CHECK(manifest.effects.empty());
    if (manifest.materials.size() == 1) {
        const pack::MaterialDecl& material = manifest.materials[0];
        OA_CHECK(material.base == "textures/armcom.rgba");
        OA_CHECK(material.normal == "textures/armcom-normal.rgba");
        OA_CHECK(material.roughness == "textures/armcom-rough.rgba");
        OA_CHECK(material.emissive == "textures/armcom-glow.rgba");
        OA_CHECK(material.team_colour == "textures/armcom-team.rgba");
        OA_CHECK(material.base_red == 10);
        OA_CHECK(material.base_green == 20);
        OA_CHECK(material.base_blue == 30);
        OA_CHECK(material.base_alpha == 40);
        OA_CHECK(material.roughness_factor == 0.25);
        OA_CHECK(material.metallic == 1);
        OA_CHECK(material.emissive_strength == 16);
        OA_CHECK(material.tiling == 2);
        OA_CHECK(material.blend == pack::Blend::additive);
        OA_CHECK(material.two_sided);
        OA_CHECK(material.format == pack::PixelFormat::r8);
        OA_CHECK(material.frames == 4);
        OA_CHECK(material.team_first == 16);
        OA_CHECK(material.team_count == 16);
        OA_CHECK(material.base_role == pack::MapRole::data);
        OA_CHECK(material.normal_role == pack::MapRole::colour);
        OA_CHECK(material.emissive_role == pack::MapRole::data);
        OA_CHECK(material.team_colour_role == pack::MapRole::data);
    }
}

/// The example pack is five pictures, one model with two pictures of its own
/// and two shader folders.
void test_the_example_pack() {
    const std::string root = OA_GRAPHICS_PACK_EXAMPLES;
    std::vector<uint8_t> bytes;
    OA_CHECK(read_file(root + "/oagfx.yaml", bytes));
    pack::Manifest manifest;
    std::vector<pack::Problem> problems;
    OA_CHECK(pack::read_manifest(bytes, manifest, problems));
    for (const pack::Problem& problem : problems)
        std::fprintf(stderr, "%s\n", pack::describe(problem).c_str());
    OA_CHECK(manifest.id == "example-units");
    OA_CHECK(manifest.priority == 10);
    OA_CHECK(manifest.supported_games == std::vector<std::string>{"totala"});
    OA_CHECK(manifest.licence.find("GPL-3.0-only") != std::string::npos);
    OA_CHECK(manifest.requires_engine.empty());
    OA_CHECK(manifest.assets.size() == 8);
    OA_CHECK(manifest.materials.size() == 1);
    OA_CHECK(manifest.suns.empty());
    OA_CHECK(manifest.effects.empty());
    OA_CHECK(
        (manifest.shaders ==
         std::vector<std::string>{"shaders/predator-cloak", "shaders/damage-flash"})
    );
    int textures = 0;
    int own_pictures = 0;
    int models = 0;
    const std::string own = manifest.id + "/";
    for (const pack::Asset& asset : manifest.assets) {
        if (asset.role == pack::AssetRole::texture)
            ++textures;
        if (asset.role == pack::AssetRole::model)
            ++models;
        std::vector<uint8_t> file;
        OA_CHECK(read_file(root + "/" + asset.file, file));
        if (asset.role == pack::AssetRole::texture) {
            OA_CHECK(file.size() == 64u * 64u * 4u);
            // A picture of the model's own is named under the pack's id; the
            // others take a shipped texture's name.
            if (asset.original.starts_with(own))
                ++own_pictures;
            else
                OA_CHECK(asset.original.find('/') == std::string::npos);
            OA_CHECK(asset.original.find('.') == std::string::npos);
        }
        if (asset.role == pack::AssetRole::model) {
            OA_CHECK(asset.original == "objects3d/armcom.3do");
            OA_CHECK(file.size() >= 4);
            OA_CHECK(file[0] == 'g' && file[1] == 'l' && file[2] == 'T' && file[3] == 'F');
            // Its body takes one of the pack's own pictures and its other
            // part the second, in its owner's colour; the file fits both.
            OA_CHECK(asset.surfaces.size() == 2);
            if (asset.surfaces.size() == 2) {
                OA_CHECK(asset.surfaces[0].material == "body");
                OA_CHECK(asset.surfaces[0].texture == "example-units/armcom-body");
                OA_CHECK(!asset.surfaces[0].owner_colour);
                OA_CHECK(asset.surfaces[1].material == "owner");
                OA_CHECK(asset.surfaces[1].texture == "example-units/armcom-owner");
                OA_CHECK(asset.surfaces[1].owner_colour);
            }
            const auto model =
                oa::formats::gltf::load_binary(file, oa::formats::gltf::Detail::surfaces);
            OA_CHECK(model.ok());
            if (model.ok())
                OA_CHECK(pack::model_surface_problem(asset.surfaces, *model.value).empty());
        }
    }
    OA_CHECK(textures == 7);
    OA_CHECK(own_pictures == 2);
    OA_CHECK(models == 1);
    if (!manifest.materials.empty()) {
        OA_CHECK(manifest.materials[0].blend == pack::Blend::cutout);
        OA_CHECK(manifest.materials[0].roughness_factor == 0.6);
        OA_CHECK(manifest.materials[0].team_count == 16);
        OA_CHECK(manifest.materials[0].frames == 1);
    }
    for (const std::string& folder : manifest.shaders) {
        std::vector<uint8_t> shader;
        OA_CHECK(read_file(root + "/" + folder + "/oashader.yaml", shader));
    }
}

/// Leaving supportedGames out means the base game. A bad list is refused.
void test_supported_games() {
    pack::Manifest omitted;
    std::vector<pack::Problem> problems;
    OA_CHECK(pack::read_manifest(as_bytes(kSmall), omitted, problems));
    OA_CHECK(omitted.supported_games == std::vector<std::string>{"totala"});

    const std::string both = std::string{kSmall} + "supportedGames: [totala, kingdoms]\n";
    pack::Manifest listed;
    problems.clear();
    OA_CHECK(pack::read_manifest(as_bytes(both), listed, problems));
    OA_CHECK(listed.supported_games == (std::vector<std::string>{"totala", "kingdoms"}));

    const std::string empty = std::string{kSmall} + "supportedGames: []\n";
    pack::Manifest kept;
    kept.id = "keep";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(empty), kept, problems));
    OA_CHECK(kept.id == "keep");

    const std::string bare = std::string{kSmall} + "supportedGames: totala\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(bare), kept, problems));
    OA_CHECK(kept.id == "keep");

    const std::string repeated = std::string{kSmall} + "supportedGames: [totala, totala]\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(repeated), kept, problems));
    bool saw_repeat = false;
    for (const pack::Problem& problem : problems) {
        if (problem.message.find("is repeated") != std::string::npos)
            saw_repeat = true;
    }
    OA_CHECK(saw_repeat);

    const std::string unknown = std::string{kSmall} + "supportedGames: [nope]\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(unknown), kept, problems));

    std::string too_many = std::string{kSmall} + "supportedGames: [";
    for (int index = 0; index < 17; ++index) {
        if (index != 0)
            too_many += ", ";
        too_many += "totala";
    }
    too_many += "]\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(too_many), kept, problems));
    bool saw_cap = false;
    for (const pack::Problem& problem : problems) {
        if (problem.message.find("at most") != std::string::npos)
            saw_cap = true;
    }
    OA_CHECK(saw_cap);

    const std::string no_licence =
        "oagfx: 1\nid: example-units\nname: Example units\nversion: \"1.0\"\n"
        "author:\n  name: The Open Annihilation Authors\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(no_licence), kept, problems));
    OA_CHECK(kept.id == "keep");
    bool saw_licence = false;
    for (const pack::Problem& problem : problems) {
        if (problem.key == "licence")
            saw_licence = true;
    }
    OA_CHECK(saw_licence);

    const std::string old_key = std::string{kSmall} + "game: totala\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(old_key), kept, problems));
    OA_CHECK(kept.id == "keep");
    bool saw_game = false;
    for (const pack::Problem& problem : problems) {
        if (problem.key == "game")
            saw_game = true;
    }
    OA_CHECK(saw_game);

    const std::string plague =
        std::string{kSmall} + "supportedGames: [kingdoms]\nrequiredExpansions: [iron-plague]\n";
    pack::Manifest accepted;
    problems.clear();
    OA_CHECK(pack::read_manifest(as_bytes(plague), accepted, problems));
    OA_CHECK(accepted.supported_games == std::vector<std::string>{"kingdoms"});
    OA_CHECK(accepted.required_expansions == std::vector<std::string>{"iron-plague"});

    const std::string as_game = std::string{kSmall} + "supportedGames: [iron-plague]\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(as_game), kept, problems));
    bool saw_base = false;
    for (const pack::Problem& problem : problems) {
        if (problem.message.find("'iron-plague' is not a base game") != std::string::npos)
            saw_base = true;
    }
    OA_CHECK(saw_base);

    const std::string demo_only = std::string{kSmall} + "supportedGames: [kingdoms-demo]\n"
                                                        "requiredExpansions: [iron-plague]\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(demo_only), kept, problems));
    bool saw_demo = false;
    for (const pack::Problem& problem : problems) {
        if (problem.message.find("extends none of the supported games") != std::string::npos &&
            problem.message.find("Total Annihilation: Kingdoms demo") != std::string::npos)
            saw_demo = true;
    }
    OA_CHECK(saw_demo);

    const std::string both_titles = std::string{kSmall} +
                                    "supportedGames: [kingdoms, kingdoms-demo]\n"
                                    "requiredExpansions: [iron-plague]\n";
    pack::Manifest with_demo;
    problems.clear();
    OA_CHECK(pack::read_manifest(as_bytes(both_titles), with_demo, problems));
    OA_CHECK(problems.empty());
    const std::vector<std::string> both_games{"kingdoms", "kingdoms-demo"};
    const std::vector<std::string> iron{"iron-plague"};
    OA_CHECK(with_demo.supported_games == both_games);
    OA_CHECK(with_demo.required_expansions == iron);
}

/// The same field, read by a mod, a map pack, a language pack and a graphics pack.
void test_four_kinds_agree() {
    const std::string games = "supportedGames: [totala, kingdoms]\nrequiredExpansions: [music]\n";
    const std::string mod = "oamod: 1\n"
                            "id: sample\n"
                            "name: t\n"
                            "version: \"1\"\n"
                            "requires: {base: ta-3.1c, catalogue: 1}\n"
                            "author: {name: unknown}\n"
                            "packaging: {revision: 1, date: 2026-10-04, packager: t}\n" +
                            games;
    const auto resolved = oa::data::mod_profile::resolve_profile(as_bytes(mod), "oamod.yaml");
    OA_CHECK(resolved.resolution.has_value());
    if (!resolved.resolution)
        return;
    const std::string map = "oamap: 1\n"
                            "id: archipelago\n"
                            "name: Archipelago Pack\n"
                            "version: \"1\"\n"
                            "author: {name: Core Prime}\n"
                            "packaging: {revision: 1, date: 2026-11-01, packager: t}\n"
                            "maps:\n"
                            "  - stem: isle\n" +
                            games;
    oa::data::map_pack::Manifest map_manifest;
    std::vector<oa::data::map_pack::Problem> map_problems;
    OA_CHECK(
        oa::data::map_pack::read_manifest(
            as_bytes(map), oa::data::map_pack::ManifestUse::source, map_manifest, map_problems
        )
    );
    const std::string language = "oalang: 1\n"
                                 "tag: zh-Hans\n"
                                 "word: Chinese\n" +
                                 games;
    oa::data::languages::PackManifest language_manifest;
    std::string language_error;
    OA_CHECK(
        oa::data::languages::read_manifest(as_bytes(language), language_manifest, &language_error)
    );
    const std::string graphics = std::string{kSmall} + games;
    pack::Manifest graphics_manifest;
    std::vector<pack::Problem> graphics_problems;
    OA_CHECK(pack::read_manifest(as_bytes(graphics), graphics_manifest, graphics_problems));

    const std::vector<std::string> wanted_games{"totala", "kingdoms"};
    const std::vector<std::string> wanted_expansions{"music"};
    OA_CHECK(resolved.resolution->profile.supported_games == wanted_games);
    OA_CHECK(resolved.resolution->profile.required_expansions == wanted_expansions);
    OA_CHECK(map_manifest.supported_games == wanted_games);
    OA_CHECK(map_manifest.required_expansions == wanted_expansions);
    OA_CHECK(language_manifest.supported_games == wanted_games);
    OA_CHECK(language_manifest.required_expansions == wanted_expansions);
    OA_CHECK(graphics_manifest.supported_games == wanted_games);
    OA_CHECK(graphics_manifest.required_expansions == wanted_expansions);

    const std::string bad = "supportedGames: [nope]\n";
    const auto bad_mod = oa::data::mod_profile::resolve_profile(
        as_bytes(
            "oamod: 1\n"
            "id: sample\n"
            "name: t\n"
            "version: \"1\"\n"
            "requires: {base: ta-3.1c, catalogue: 1}\n"
            "author: {name: unknown}\n"
            "packaging: {revision: 1, date: 2026-10-04, packager: t}\n" +
            bad
        ),
        "oamod.yaml"
    );
    OA_CHECK(!bad_mod.resolution.has_value());
    std::string mod_text;
    for (const oa::data::mod_profile::Diagnostic& diagnostic : bad_mod.errors) {
        if (diagnostic.message.find("is not a base game") != std::string::npos)
            mod_text = diagnostic.message;
    }
    std::vector<oa::data::map_pack::Problem> bad_map_problems;
    oa::data::map_pack::Manifest ignored_map;
    OA_CHECK(!oa::data::map_pack::read_manifest(
        as_bytes(
            "oamap: 1\n"
            "id: archipelago\n"
            "name: Archipelago Pack\n"
            "version: \"1\"\n"
            "author: {name: Core Prime}\n"
            "packaging: {revision: 1, date: 2026-11-01, packager: t}\n"
            "maps:\n"
            "  - stem: isle\n" +
            bad
        ),
        oa::data::map_pack::ManifestUse::source,
        ignored_map,
        bad_map_problems
    ));
    std::string map_text;
    for (const oa::data::map_pack::Problem& problem : bad_map_problems) {
        if (problem.message.find("is not a base game") != std::string::npos)
            map_text = problem.message;
    }
    std::string language_text;
    oa::data::languages::PackManifest ignored_language;
    OA_CHECK(!oa::data::languages::read_manifest(
        as_bytes("oalang: 1\ntag: zh-Hans\nword: Chinese\n" + bad), ignored_language, &language_text
    ));
    std::vector<pack::Problem> bad_graphics;
    pack::Manifest ignored_graphics;
    OA_CHECK(
        !pack::read_manifest(as_bytes(std::string{kSmall} + bad), ignored_graphics, bad_graphics)
    );
    std::string graphics_text;
    for (const pack::Problem& problem : bad_graphics) {
        if (problem.message.find("is not a base game") != std::string::npos)
            graphics_text = problem.message;
    }
    OA_CHECK(!mod_text.empty());
    OA_CHECK(mod_text == map_text);
    OA_CHECK(map_text == graphics_text);
    OA_CHECK(language_text.find(graphics_text) != std::string::npos);
}

/// Damaged manifests are refused without reading past the document.
void test_hostile_manifests() {
    const std::string text{kSmall};
    for (int index = 0; index < 4096; ++index) {
        std::string damaged = text;
        damaged[static_cast<std::size_t>(index) % damaged.size()] = static_cast<char>(index * 17);
        if (index % 5 == 0)
            damaged.resize(static_cast<std::size_t>(index % 64));
        pack::Manifest manifest;
        std::vector<pack::Problem> problems;
        static_cast<void>(pack::read_manifest(as_bytes(damaged), manifest, problems));
    }
    const std::string huge(300000, 'A');
    pack::Manifest manifest;
    std::vector<pack::Problem> problems;
    OA_CHECK(!pack::read_manifest(as_bytes(huge), manifest, problems));
    const std::string nuls(64, '\0');
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(nuls), manifest, problems));
}

/// A manifest past the profile's 256 KiB, naming more than 4096 assets, is
/// read; one past the manifest's own limits is refused, naming them.
void test_a_long_manifest() {
    const auto with_assets = [](std::size_t count) {
        std::string text = std::string{kSmall} + "assets:\n";
        for (std::size_t index = 0; index < count; ++index) {
            const std::string name = "f" + std::to_string(index);
            text += "  - original: " + name + "\n    file: " + name +
                    ".rgba\n    role: texture\n    width: 1\n    height: 1\n";
        }
        return text;
    };
    const std::string long_text = with_assets(5000);
    OA_CHECK(long_text.size() > 256 * 1024);
    pack::Manifest manifest;
    std::vector<pack::Problem> problems;
    OA_CHECK(pack::read_manifest(as_bytes(long_text), manifest, problems));
    OA_CHECK(manifest.assets.size() == 5000);
    if (manifest.assets.size() == 5000)
        OA_CHECK(manifest.assets[4999].original == "f4999");

    std::string too_long = long_text;
    too_long.resize(pack::most_manifest_bytes + 1, '#');
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(too_long), manifest, problems));
    OA_CHECK(!problems.empty() && problems.front().message == "the text is longer than 8 MiB");

    const std::string too_many = with_assets(pack::most_assets + 1);
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(too_many), manifest, problems));
    OA_CHECK(
        !problems.empty() && problems.front().message == "assets lists 32769 assets; at most 32768"
    );
}

/// A colon in a file or shader folder path is refused, and the manifest is unchanged.
void test_a_colon_in_a_path_is_refused() {
    const std::string file = std::string{kSmall} + "assets:\n"
                                                   "  - original: armpanel3\n"
                                                   "    file: C:/x\n"
                                                   "    role: texture\n"
                                                   "    width: 1\n"
                                                   "    height: 1\n";
    pack::Manifest manifest;
    manifest.id = "keep";
    std::vector<pack::Problem> problems;
    OA_CHECK(!pack::read_manifest(as_bytes(file), manifest, problems));
    OA_CHECK(manifest.id == "keep");
    bool saw_colon = false;
    for (const pack::Problem& problem : problems) {
        if (problem.message.find("colon") != std::string::npos)
            saw_colon = true;
    }
    OA_CHECK(saw_colon);

    const std::string shader = std::string{kSmall} + "shaders: [C:/x]\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(shader), manifest, problems));
    OA_CHECK(manifest.id == "keep");
    saw_colon = false;
    for (const pack::Problem& problem : problems) {
        if (problem.message.find("colon") != std::string::npos)
            saw_colon = true;
    }
    OA_CHECK(saw_colon);
}

/// A sun is the played map's name and three whole numbers. 0 and 255 are in
/// range. 256 is not, a missing direction is not, and a key the standard does
/// not name leaves the caller's manifest unchanged.
void test_a_sun() {
    const std::string text = std::string{kSmall} + "suns:\n"
                                                   "  - map: maps/dry\n"
                                                   "    direction: [255, 0, 128]\n";
    pack::Manifest manifest;
    std::vector<pack::Problem> problems;
    OA_CHECK(pack::read_manifest(as_bytes(text), manifest, problems));
    OA_CHECK(problems.empty());
    OA_CHECK(manifest.suns.size() == 1);
    if (manifest.suns.size() == 1) {
        OA_CHECK(manifest.suns[0].map == "maps/dry");
        OA_CHECK(manifest.suns[0].x == 255);
        OA_CHECK(manifest.suns[0].y == 0);
        OA_CHECK(manifest.suns[0].z == 128);
    }

    pack::Manifest kept;
    kept.id = "keep";
    const std::string high = std::string{kSmall} + "suns:\n"
                                                   "  - map: maps/dry\n"
                                                   "    direction: [256, 0, 0]\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(high), kept, problems));
    OA_CHECK(kept.id == "keep");
    OA_CHECK(kept.suns.empty());

    // A direction that is not a whole number leaves the caller's manifest as it was.
    const std::string fraction = std::string{kSmall} + "suns:\n"
                                                       "  - map: maps/dry\n"
                                                       "    direction: [1.5, 128, 128]\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(fraction), kept, problems));
    OA_CHECK(kept.id == "keep");
    OA_CHECK(kept.suns.empty());
    OA_CHECK(problems.size() == 2);

    const std::string missing = std::string{kSmall} + "suns:\n"
                                                      "  - map: maps/dry\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(missing), kept, problems));
    OA_CHECK(kept.id == "keep");
    OA_CHECK(kept.suns.empty());

    const std::string unknown = std::string{kSmall} + "suns:\n"
                                                      "  - map: maps/dry\n"
                                                      "    direction: [255, 128, 128]\n"
                                                      "    brand: 1\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(unknown), kept, problems));
    OA_CHECK(kept.id == "keep");
    OA_CHECK(kept.suns.empty());

    const pack::SunDecl unset;
    OA_CHECK(unset.x == 128);
    OA_CHECK(unset.y == 128);
    OA_CHECK(unset.z == 128);

    auto suns_text = [](int count, bool spoil_last) {
        std::string many = std::string{kSmall} + "suns:\n";
        for (int index = 0; index < count; ++index) {
            if (spoil_last && index + 1 == count) {
                many += "  - 1\n";
                continue;
            }
            many += "  - map: maps/m";
            many += std::to_string(index);
            many += "\n    direction: [128, 128, 128]\n";
        }
        return many;
    };
    pack::Manifest full;
    problems.clear();
    OA_CHECK(pack::read_manifest(as_bytes(suns_text(4096, false)), full, problems));
    OA_CHECK(problems.empty());
    OA_CHECK(full.suns.size() == 4096);
    if (full.suns.size() == 4096) {
        OA_CHECK(full.suns.front().x == 128);
        OA_CHECK(full.suns.back().map == "maps/m4095");
    }
    // One past the cap is refused for the count alone. The last entry is not a
    // sun, and that fault stays unread: the list stopped at the cap.
    pack::Manifest overflow;
    overflow.id = "keep";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(suns_text(4097, true)), overflow, problems));
    OA_CHECK(overflow.id == "keep");
    OA_CHECK(overflow.suns.empty());
    OA_CHECK(problems.size() == 1);
    bool capped = false;
    for (const pack::Problem& problem : problems) {
        if (problem.message.find("at most") != std::string::npos)
            capped = true;
    }
    OA_CHECK(capped);
}

/// A pack names whole-picture effects. An unknown parameter is refused.
void test_picture_effects() {
    const std::string named = std::string{kSmall} + "effects:\n"
                                                    "  - name: vignette\n"
                                                    "    strength: 0.5\n"
                                                    "  - name: warm\n";
    pack::Manifest manifest;
    std::vector<pack::Problem> problems;
    OA_CHECK(pack::read_manifest(as_bytes(named), manifest, problems));
    OA_CHECK(problems.empty());
    OA_CHECK(manifest.effects.size() == 2);
    if (manifest.effects.size() == 2) {
        OA_CHECK(manifest.effects[0].effect == pack::PictureEffect::vignette);
        OA_CHECK(manifest.effects[0].strength == 0.5);
        OA_CHECK(manifest.effects[1].effect == pack::PictureEffect::warm);
        OA_CHECK(manifest.effects[1].strength == 1);
    }

    const std::string unknown = std::string{kSmall} + "effects:\n"
                                                      "  - name: vignette\n"
                                                      "    speed: 1\n";
    pack::Manifest kept;
    kept.id = "keep";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(unknown), kept, problems));
    OA_CHECK(kept.id == "keep");
    OA_CHECK(kept.effects.empty());
    bool saw_parameter = false;
    for (const pack::Problem& problem : problems) {
        if (problem.message.find("unknown parameter") != std::string::npos)
            saw_parameter = true;
    }
    OA_CHECK(saw_parameter);

    const std::string blur = std::string{kSmall} + "effects:\n"
                                                   "  - name: blur\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(blur), kept, problems));
    OA_CHECK(kept.id == "keep");
    bool saw_list = false;
    for (const pack::Problem& problem : problems) {
        if (problem.message.find("vignette, warm, cool, mono or sharpen") != std::string::npos)
            saw_list = true;
    }
    OA_CHECK(saw_list);

    const std::string empty = std::string{kSmall} + "effects: []\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(empty), kept, problems));
    OA_CHECK(kept.id == "keep");
    OA_CHECK(kept.effects.empty());

    const std::string twice = std::string{kSmall} + "effects:\n"
                                                    "  - name: mono\n"
                                                    "  - name: mono\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(twice), kept, problems));
    OA_CHECK(kept.id == "keep");
    OA_CHECK(kept.effects.empty());

    // Strength 0 is none of the effect. The lowest accepted strength is 0, not 1.
    const std::string none = std::string{kSmall} + "effects:\n"
                                                   "  - name: mono\n"
                                                   "    strength: 0\n";
    pack::Manifest quiet;
    problems.clear();
    OA_CHECK(pack::read_manifest(as_bytes(none), quiet, problems));
    OA_CHECK(problems.empty());
    OA_CHECK(quiet.effects.size() == 1);
    if (quiet.effects.size() == 1)
        OA_CHECK(quiet.effects[0].strength == 0);

    const std::string five = std::string{kSmall} + "effects:\n"
                                                   "  - name: vignette\n"
                                                   "  - name: warm\n"
                                                   "  - name: cool\n"
                                                   "  - name: mono\n"
                                                   "  - name: sharpen\n";
    pack::Manifest full;
    problems.clear();
    OA_CHECK(pack::read_manifest(as_bytes(five), full, problems));
    OA_CHECK(problems.empty());
    OA_CHECK(full.effects.size() == 5);

    const std::string strong = std::string{kSmall} + "effects:\n"
                                                     "  - name: vignette\n"
                                                     "    strength: 2\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(strong), kept, problems));
    OA_CHECK(kept.id == "keep");
    OA_CHECK(kept.effects.empty());

    const std::string blank = std::string{kSmall} + "effects:\n"
                                                    "  - name: warm\n"
                                                    "    \"\": 1\n";
    problems.clear();
    OA_CHECK(!pack::read_manifest(as_bytes(blank), kept, problems));
    OA_CHECK(kept.id == "keep");
    OA_CHECK(kept.effects.empty());
    bool saw_blank = false;
    for (const pack::Problem& problem : problems) {
        if (problem.message.find("unknown parameter") != std::string::npos)
            saw_blank = true;
    }
    OA_CHECK(saw_blank);
}

/// A pack with one model of two surfaces and one kept piece, and its pictures.
constexpr std::string_view kSurfaces = R"(oagfx: 1
id: lodes
name: Lodes
version: "1.0"
author:
  name: The Open Annihilation Authors
licence: Original work.
assets:
  - original: objects3d/lode.3do
    file: lode.glb
    role: model
    surfaces:
      - material: Stone Body
        texture: lodes/stone
      - material: Banner
        texture: lodes/banner
        owner-colour: true
    kept-pieces: [spinner, "Glyph 2"]
  - original: lodes/stone
    file: stone.rgba
    role: texture
    width: 1
    height: 1
  - original: lodes/banner
    file: banner.rgba
    role: texture
    width: 1
    height: 1
)";

/// Reads the surfaces pack with one text replaced, and requires exactly one
/// problem, described as `expected`.
void refused_surfaces(std::string_view from, std::string_view to, std::string_view expected) {
    std::string text{kSurfaces};
    const std::size_t at = text.find(from);
    OA_CHECK(at != std::string::npos);
    if (at == std::string::npos)
        return;
    text.replace(at, from.size(), to);
    pack::Manifest kept;
    kept.id = "keep";
    std::vector<pack::Problem> problems;
    OA_CHECK(!pack::read_manifest(as_bytes(text), kept, problems));
    OA_CHECK(kept.id == "keep");
    OA_CHECK(problems.size() == 1);
    if (problems.empty())
        return;
    if (pack::describe(problems.front()) != expected)
        std::fprintf(stderr, "  read: %s\n", pack::describe(problems.front()).c_str());
    OA_CHECK(pack::describe(problems.front()) == expected);
}

void test_model_surfaces() {
    pack::Manifest manifest;
    std::vector<pack::Problem> problems;
    OA_CHECK(pack::read_manifest(as_bytes(kSurfaces), manifest, problems));
    OA_CHECK(problems.empty());
    OA_CHECK(manifest.assets.size() == 3);
    if (manifest.assets.size() == 3) {
        const pack::Asset& model = manifest.assets[0];
        OA_CHECK(model.surfaces.size() == 2);
        if (model.surfaces.size() == 2) {
            OA_CHECK(model.surfaces[0].material == "Stone Body");
            OA_CHECK(model.surfaces[0].texture == "lodes/stone");
            OA_CHECK(!model.surfaces[0].owner_colour);
            OA_CHECK(model.surfaces[1].material == "Banner");
            OA_CHECK(model.surfaces[1].texture == "lodes/banner");
            OA_CHECK(model.surfaces[1].owner_colour);
        }
        OA_CHECK((model.kept_pieces == std::vector<std::string>{"spinner", "Glyph 2"}));
        OA_CHECK(manifest.assets[1].surfaces.empty() && manifest.assets[1].kept_pieces.empty());
    }

    // The lists themselves.
    const std::string surfaces_text =
        "surfaces:\n      - material: Stone Body\n        texture: lodes/stone\n"
        "      - material: Banner\n        texture: lodes/banner\n        owner-colour: true\n";
    refused_surfaces(
        surfaces_text,
        "surfaces: []\n",
        "oagfx.yaml:12:15: assets[0].surfaces: surfaces must be a list of 1 to 256; leave the key "
        "out for none"
    );
    std::string many = "surfaces:\n";
    for (int index = 0; index < 257; ++index)
        many += "      - {material: m" + std::to_string(index) + ", texture: lodes/stone}\n";
    refused_surfaces(
        surfaces_text,
        many,
        "oagfx.yaml:13:7: assets[0].surfaces: surfaces must be a list of 1 to 256; leave the key "
        "out for none"
    );
    refused_surfaces(
        "[spinner, \"Glyph 2\"]",
        "spinner",
        "oagfx.yaml:18:18: assets[0].kept-pieces: kept-pieces must be a list of 1 to 256; leave "
        "the key out for none"
    );
    refused_surfaces(
        "\"Glyph 2\"",
        "SPINNER",
        "oagfx.yaml:18:28: assets[0].kept-pieces[1]: assets[0].kept-pieces[1] repeats an earlier "
        "piece"
    );
    refused_surfaces(
        "\"Glyph 2\"",
        "\"" + std::string(257, 'p') + "\"",
        "oagfx.yaml:18:28: assets[0].kept-pieces[1]: assets[0].kept-pieces[1] must be 1 to 256 "
        "bytes with no control character"
    );
    refused_surfaces(
        "\"Glyph 2\"",
        "7",
        "oagfx.yaml:18:28: assets[0].kept-pieces[1]: assets[0].kept-pieces[1] must be 1 to 256 "
        "bytes with no control character"
    );

    // One surface.
    refused_surfaces(
        "material: Banner",
        "material: Stone Body",
        "oagfx.yaml:15:19: assets[0].surfaces[1].material: material repeats an earlier surface"
    );
    refused_surfaces(
        "material: Banner",
        "material: \"a\\tb\"",
        "oagfx.yaml:15:19: assets[0].surfaces[1].material: assets[0].surfaces[1].material must be "
        "1 to 256 bytes with no control character"
    );
    refused_surfaces(
        "owner-colour: true",
        "owner-colour: 1",
        "oagfx.yaml:17:23: assets[0].surfaces[1].owner-colour: owner-colour must be true or false"
    );
    refused_surfaces(
        "        texture: lodes/stone\n",
        "",
        "oagfx.yaml:13:9: assets[0].surfaces[0].texture: texture is required"
    );
    refused_surfaces(
        "material: Stone Body\n        ",
        "",
        "oagfx.yaml:13:9: assets[0].surfaces[0].material: material is required"
    );
    refused_surfaces(
        "owner-colour: true",
        "team-colour: true",
        "oagfx.yaml:17:22: assets[0].surfaces[1].team-colour: team-colour is not a key of "
        "assets[0].surfaces[1]"
    );

    // Whose picture a surface names.
    refused_surfaces(
        "texture: lodes/banner",
        "texture: armpanel3",
        "oagfx.yaml:16:18: assets[0].surfaces[1].texture: texture must start with lodes/"
    );
    const std::string not_a_picture =
        "assets[0].surfaces[1].texture: texture must be the original of an rgba8 texture of this "
        "pack with no frame or team";
    refused_surfaces(
        "texture: lodes/banner", "texture: lodes/absent", "oagfx.yaml:16:18: " + not_a_picture
    );
    for (const char* key : {"frame: 0", "team: 0", "format: r8"})
        refused_surfaces(
            "file: banner.rgba\n",
            std::string("file: banner.rgba\n    ") + key + "\n",
            "oagfx.yaml:16:18: " + not_a_picture
        );
    // A picture that is itself refused is the one problem named.
    refused_surfaces(
        "file: banner.rgba\n    role: texture\n    width: 1\n",
        "file: banner.rgba\n    role: texture\n",
        "oagfx.yaml:24:5: assets[2].width: width is required"
    );

    // A texture has neither key.
    refused_surfaces(
        "file: stone.rgba\n",
        "file: stone.rgba\n    kept-pieces: [a]\n",
        "oagfx.yaml:21:18: assets[1].kept-pieces: kept-pieces is only a key of a model"
    );
}

void test_a_model_has_what_its_surfaces_ask() {
    namespace gltf = oa::formats::gltf;
    const std::vector<pack::ModelSurface> surfaces{
        {"Stone", "lodes/stone", false}, {"Banner", "lodes/banner", true}
    };
    gltf::Primitive part;
    part.positions.assign(9, 0);
    part.coordinates.assign(6, 0);
    part.material = 1;
    gltf::Document good;
    good.materials = {{"Banner", false}, {"Stone", true}, {"Spare", false}, {"", false}};
    good.meshes.resize(2);
    good.meshes[1].primitives.push_back(part);
    OA_CHECK(pack::model_surface_problem(surfaces, good).empty());

    // Without surfaces nothing is asked, whatever the file holds.
    gltf::Document bare = good;
    bare.meshes[1].primitives[0].material = gltf::no_material;
    OA_CHECK(pack::model_surface_problem({}, bare).empty());
    OA_CHECK(
        pack::model_surface_problem(surfaces, bare) ==
        "has a part with no material, and its surfaces must cover every part"
    );

    gltf::Document lacks = good;
    lacks.materials[0].name = "banner";
    OA_CHECK(
        pack::model_surface_problem(surfaces, lacks) ==
        "has no material \"Banner\", which its surfaces list"
    );
    gltf::Document unlisted = good;
    unlisted.meshes[1].primitives[0].material = 2;
    OA_CHECK(
        pack::model_surface_problem(surfaces, unlisted) ==
        "has a part of the material \"Spare\", which its surfaces do not list"
    );
    unlisted.materials[2].name = "a\x07z";
    OA_CHECK(
        pack::model_surface_problem(surfaces, unlisted) ==
        "has a part of the material whose name holds a control character, which its surfaces do "
        "not list"
    );
    gltf::Document unnamed = good;
    unnamed.meshes[1].primitives[0].material = 3;
    OA_CHECK(
        pack::model_surface_problem(surfaces, unnamed) ==
        "has a part whose material has no name, and its surfaces must cover every part"
    );
    gltf::Document flat = good;
    flat.meshes[1].primitives[0].coordinates.clear();
    OA_CHECK(
        pack::model_surface_problem(surfaces, flat) ==
        "has a part of the material \"Stone\" with no picture coordinates (TEXCOORD_0)"
    );
}

void test_a_model_has_a_node_for_each_kept_piece() {
    namespace gltf = oa::formats::gltf;
    gltf::Document model;
    model.nodes.resize(3);
    model.nodes[0].name = "base";
    model.nodes[1].name = "Spinner";
    const std::vector<std::string> none;
    const std::vector<std::string> held{"spinner", "BASE"};
    OA_CHECK(pack::model_kept_piece_problem(none, model).empty());
    // A node's name differs from the piece's by its case alone.
    OA_CHECK(pack::model_kept_piece_problem(held, model).empty());
    const std::vector<std::string> lacks{"base", "star", "arm"};
    OA_CHECK(
        pack::model_kept_piece_problem(lacks, model) ==
        "has no node \"star\", which its kept pieces list"
    );
    const std::vector<std::string> near_miss{"spinner2"};
    OA_CHECK(
        pack::model_kept_piece_problem(near_miss, model) ==
        "has no node \"spinner2\", which its kept pieces list"
    );
}

} // namespace

int main() {
    test_archive_names();
    test_a_backslash_is_not_stored_form();
    test_an_unknown_key_is_refused();
    test_every_field();
    test_the_example_pack();
    test_supported_games();
    test_four_kinds_agree();
    test_hostile_manifests();
    test_a_long_manifest();
    test_a_colon_in_a_path_is_refused();
    test_a_sun();
    test_picture_effects();
    test_model_surfaces();
    test_a_model_has_what_its_surfaces_ask();
    test_a_model_has_a_node_for_each_kept_piece();
    return oa::test::check_exit_status();
}
