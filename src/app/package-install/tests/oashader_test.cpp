// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Install Damage Flash, replace it, reinstall it and recover an interrupted
// replacement. Check the refusals before any of them can replace a good copy.
#include "oa/app/content/library.hpp"
#include "oa/app/package_install.hpp"
#include "oa/app/package_install/inbox.hpp"
#include "oa/app/package_install/prompts.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/test/check.hpp"
#include "oa/test/make_link.hpp"
#include "oa/test/raw_zip.hpp"
#include "oa/test/scratch_directory.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace {

namespace fs = std::filesystem;
namespace install = oa::app::package_install;
namespace raw = oa::test::raw_zip;

/// Reads the example or an installed copy as it was written.
std::string contents(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    OA_CHECK(stream.good());
    return {std::istreambuf_iterator<char>(stream), {}};
}

/// Checks the plan and the answer offered for the package on disk.
void question(const fs::path& file, install::PlanKind expected, install::Answer answer) {
    const auto opened = install::open_package(file);
    OA_CHECK(opened.package);
    if (!opened.package)
        return;
    const auto& kind = *opened.package->kind;
    const auto& incoming = opened.package->incoming;
    const auto root = file.parent_path() / "Shaders";
    const auto plan = kind.plan(incoming, install::folder_hooks(kind, root));
    OA_CHECK(plan.target == "damage-flash" && plan.kind == expected);
    const auto asked =
        install::question_prompt(kind, plan, incoming, "flash.oashader", root, false);
    OA_CHECK(asked.prompt.title.find("SHADER") != std::string::npos);
    for (const auto& line : asked.prompt.paragraphs)
        OA_CHECK(line.text.find("revision") == std::string::npos);
    OA_CHECK(
        asked.answers.size() == 2 && asked.answers.front() == install::Answer::cancel &&
        asked.answers.back() == answer
    );
    OA_CHECK(
        !asked.prompt.paragraphs.empty() &&
        asked.prompt.paragraphs.front().text.find("Damage Flash") != std::string::npos
    );
}

/// Exercises the same file installs as the menu and checks the files left after a stop.
void installs(const fs::path& player) {
    const auto example = fs::path(OA_EXAMPLE_SHADERS) / "damage-flash";
    const auto manifest = contents(example / "oashader.yaml");
    const auto source = contents(example / "damage-flash.glsl");
    const auto file = player / "flash.oashader";
    const auto root = player / "Shaders";
    const auto target = root / "damage-flash";
    const auto write = [&](const std::string& yaml, const std::string& glsl) {
        const auto archive = raw::build_raw_archive({
            raw::stored_text("flash/oashader.yaml", yaml),
            raw::stored_text("flash/damage-flash.glsl", glsl),
        });
        std::ofstream stream(file, std::ios::binary);
        stream.write(
            reinterpret_cast<const char*>(archive.bytes.data()),
            static_cast<std::streamsize>(archive.bytes.size())
        );
        OA_CHECK(stream.good());
    };
    write(manifest, source);
    question(file, install::PlanKind::ask_install, install::Answer::alongside);
    const auto first = install::install_package_file(file, {}, player, {});
    OA_CHECK(first.placed && first.folder == target);
    const auto* kind = install::find_kind("oashader");
    OA_CHECK(kind);
    if (!kind || !first.placed)
        return;
    OA_CHECK(contents(target / "damage-flash.glsl") == source);
    OA_CHECK(contents(target / "oashader.yaml") == manifest);
    OA_CHECK(kind->read_installed(target).supported_games == std::vector<std::string>{"totala"});

    auto next = manifest;
    next.replace(next.find("\"1.0\""), 5, "\"1.1\"");
    write(next, source);
    question(file, install::PlanKind::ask_update, install::Answer::replace);
    OA_CHECK(install::install_package_file(file, {}, player, {}).placed);
    const auto backup = kind->read_backup(target);
    OA_CHECK(backup && backup->version == "1.0");
    OA_CHECK(kind->read_installed(target).version == "1.1");
    std::ofstream(target / "damage-flash.glsl") << "// changed";
    question(file, install::PlanKind::ask_reinstall, install::Answer::reinstall);
    OA_CHECK(install::install_package_file(file, {}, player, {}).placed);
    OA_CHECK(contents(target / "damage-flash.glsl") == source);
    OA_CHECK(contents(target / ".backup/oashader.yaml") == manifest);

    const auto old = root / ".oashader-old-damage-flash";
    const auto staged = root / ".oashader-staging-damage-flash";
    fs::create_directory(staged);
    std::ofstream(staged / "oashader.yaml", std::ios::binary) << next;
    const auto invalid = "// bad declaration\nuniform float power;\n" + source;
    std::ofstream(staged / "damage-flash.glsl", std::ios::binary) << invalid;
    const auto accepted = install::open_package(file);
    OA_CHECK(accepted.package);
    if (accepted.package) {
        install::Problem problem{};
        OA_CHECK(!install::accept_staged(*kind, staged, *accepted.package, {}, problem));
        OA_CHECK(problem.detail.find("damage-flash.glsl:2:") != std::string::npos);
    }

    fs::rename(target, old);
    const auto recovery = install::recover_changes(*kind, root);
    OA_CHECK(!recovery.skipped && !fs::exists(old) && !fs::exists(staged));
    OA_CHECK(contents(target / "oashader.yaml") == next);
    OA_CHECK(contents(target / ".backup/oashader.yaml") == manifest);

    write(manifest + "supportedGames: [kingdoms]\n", source);
    const auto wrong = install::open_package(file);
    OA_CHECK(!wrong.package && wrong.problem.refusal == install::Refusal::unfit);
    OA_CHECK(
        install::refusal_text(*kind, wrong.problem) ==
        "this package is for Total Annihilation: Kingdoms; this game is Total Annihilation 3.1c"
    );
    install::PackageOptions kingdoms{};
    kingdoms.game = "tak-30bb";
    OA_CHECK(install::open_package(file, kingdoms).package);
    write(manifest + "supportedGames: [kingdoms]\nrequiredExpansions: [iron-plague]\n", source);
    const auto missing = install::install_package_file(file, {}, player, kingdoms);
    OA_CHECK(!missing.placed && missing.detail == "This shader needs the Iron Plague expansion.");
    // The Kingdoms install has no expansion record in the player's folder.
    const auto user = player / "library";
    const auto game = user / "Kingdoms";
    fs::create_directories(game);
    oa::ui::library::Inputs inputs;
    auto& row = inputs.games.rows[static_cast<std::size_t>(
        oa::ui::library::slot_of(oa::platform::GameId::kingdoms, false)
    )];
    row.playing = true;
    row.installed = true;
    namespace languages = oa::data::languages;
    languages::InterfaceText catalogue;
    OA_CHECK(catalogue.add(contents(OA_SHADER_CATALOGUE)));
    const auto* german = languages::find_by_tag("de");
    OA_CHECK(german);
    if (german) {
        languages::set_interface_language(&catalogue, *german);
        install::post_opened_file(file);
        const auto refusal = oa::app::content::fill_library_packages(inputs, user, {}, game, {});
        languages::set_interface_language(nullptr, languages::english());
        OA_CHECK(refusal == "flash.oashader: Dieser Shader benötigt die Erweiterung Iron Plague.");
        OA_CHECK(!fs::exists(user / "Shaders/damage-flash"));
    }

    // File names and sizes from the Iron Plague bundle.
    const auto archive = [&](const char* name, uintmax_t size) {
        std::ofstream(game / name).close();
        fs::resize_file(game / name, size);
    };
    archive("IPData.hpi", 51012805);
    archive("IPEnglish.hpi", 10543045);
    archive("IPMissions.hpi", 2495231);
    archive("IPSections.hpi", 6762958);
    install::post_opened_file(file);
    const auto problem = oa::app::content::fill_library_packages(inputs, user, {}, game, {});
    OA_CHECK(problem.empty());
    OA_CHECK(contents(user / "Shaders/damage-flash/damage-flash.glsl") == source);

    write(manifest + "requiredExpansions: [iron-plague]\n", source);
    const auto mismatch = install::open_package(file);
    OA_CHECK(!mismatch.package && mismatch.problem.refusal == install::Refusal::manifest_errors);

    write(manifest, invalid);
    const auto bad = install::open_package(file);
    OA_CHECK(!bad.package);
    const auto refused = install::refused_prompt(*kind, "flash.oashader", bad.problem, false);
    bool line_shown = false;
    for (const auto& line : refused.prompt.paragraphs)
        if (line.text.find("damage-flash.glsl:2:") != std::string::npos &&
            line.text.find("uniform") != std::string::npos)
            line_shown = true;
    OA_CHECK(line_shown);
    OA_CHECK(!install::install_package_file(file, {}, player, {}).placed);
    OA_CHECK(contents(target / "oashader.yaml") == next);
    OA_CHECK(contents(target / "damage-flash.glsl") == source);
    OA_CHECK(contents(target / ".backup/oashader.yaml") == manifest);
}

} // namespace

int main() {
    const auto player = oa::test::make_scratch_directory("oa-shader-");
    installs(player);

    // Sharing folder checks must preserve a graphics pack with a linked manifest.
    const auto pack = player / "Graphics/example-units";
    fs::create_directories(pack);
    if (oa::test::make_link(
            fs::path(OA_EXAMPLE_SHADERS).parent_path() / "oagfx.yaml", pack / "oagfx.yaml"
        )) {
        const auto* graphics = install::find_kind("oagfx");
        OA_CHECK(graphics && graphics->read_installed(pack).id == "example-units");
    }
    fs::remove_all(player);
    return oa::test::check_exit_status();
}
