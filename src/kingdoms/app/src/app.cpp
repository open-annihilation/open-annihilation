// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms behind the shell's game hooks. The start refuses an option it
// cannot honour, mounts the archives, opens the main menu and says what it
// cannot do yet. It does not draw the menu, play the intro or open a window.

#include "oa/kingdoms/app/start.hpp"

#include "oa/app/shell/game_hooks.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/ui/shell.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences/identity.hpp"

#include <cstddef>
#include <cstdlib>

#include <array>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace oa::kingdoms::app {

namespace {

struct Runtime {
    std::filesystem::path folder{};
    std::unique_ptr<oa::AssetStore> store{};
    std::size_t archives_mounted{0};
    oa::kingdoms::ui::shell::OpenedScreen screen{};
    std::string problem{};
    // True once the run has taken its one frame of input.
    bool entered{false};
    bool reported{false};
};

void fail(Runtime& runtime, std::string problem) {
    runtime.problem = std::move(problem);
}

bool create_game(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    runtime.store = std::make_unique<oa::AssetStore>(runtime.folder);
    for (const auto& archive : runtime.store->discover(oa::kingdoms_discovery_plan()))
        if (archive.mounted)
            ++runtime.archives_mounted;
    const auto menu = runtime.store->read_if_present(oa::kingdoms::ui::shell::main_menu_resource);
    if (!menu) {
        fail(runtime, "This installation has no main menu screen.");
        return false;
    }
    const std::string_view text(
        reinterpret_cast<const char*>(menu->bytes.data()), menu->bytes.size()
    );
    const auto decoded = oa::formats::gui::parse(text);
    if (!decoded.ok()) {
        fail(runtime, "The main menu screen could not be read.");
        return false;
    }
    runtime.screen = oa::kingdoms::ui::shell::open_screen(*decoded.value);
    if (!runtime.screen.main_menu) {
        fail(runtime, "The screen that opened is not the main menu.");
        return false;
    }
    return true;
}

bool receive_input(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    if (runtime.entered)
        return false;
    runtime.entered = true;
    return true;
}

bool step_game(void*) {
    return true;
}

void produce_frame(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    std::cout << oa::platform::kingdoms().name << '\n'
              << "Archives mounted: " << runtime.archives_mounted << '\n';
    oa::kingdoms::ui::shell::write_menu(std::cout, runtime.screen);
    std::cout << "The intro is not played.\n"
              << "The main menu is not drawn, and its buttons do not open a game.\n"
              << "No skirmish, campaign, saved game, sound or network game can be started.\n";
    runtime.reported = true;
}

void write_problem(const std::string& problem) {
    std::cerr << problem;
    if (problem.empty() || problem.back() != '\n')
        std::cerr << '\n';
}

void open_menu(Runtime& runtime) {
    oa::app::GameHooks hooks;
    hooks.context = &runtime;
    hooks.create = create_game;
    hooks.receive_input = receive_input;
    hooks.step = step_game;
    hooks.produce_frame = produce_frame;

    oa::app::GameSession session;
    if (session.start(hooks))
        session.drive();
}

int started(const Launch& launch) {
    Runtime runtime;
    runtime.folder = launch.folder;
    if (runtime.folder.empty()) {
        if (const char* named = std::getenv("OA_KINGDOMS_GAME_DIR"))
            runtime.folder = named;
    }
    if (runtime.folder.empty())
        runtime.problem =
            "Kingdoms needs a game folder. Pass --game-dir, or set OA_KINGDOMS_GAME_DIR.";
    else if (!std::filesystem::exists(runtime.folder))
        runtime.problem =
            "The folder " + oa::platform::path_to_utf8(runtime.folder) + " does not exist.";
    else if (!oa::inspect_kingdoms_install(runtime.folder).present)
        runtime.problem = "This folder does not hold a Kingdoms installation.";
    else
        open_menu(runtime);
    if (!runtime.reported)
        write_problem(
            runtime.problem.empty() ? "Kingdoms did not reach the main menu." : runtime.problem
        );
    return runtime.reported ? 0 : 1;
}

} // namespace

int run(const Launch& launch) {
    try {
        return started(launch);
    } catch (const std::exception& error) {
        std::string message("Kingdoms could not start: ");
        message.append(error.what());
        write_problem(message);
        return 1;
    }
}

namespace {

constexpr std::array<std::string_view, 5> kHonouredOptions{
    "--game", "--game-dir", "--skip-intro", "--mute", "--preferences-file"
};

} // namespace

std::span<const std::string_view> honoured_options() noexcept {
    return kHonouredOptions;
}

int start_from_command_line(const oa::app::GameStartFacts& facts) {
    const std::string_view refused =
        oa::app::first_refused_word(facts.command_words, kHonouredOptions);
    if (!refused.empty()) {
        std::string message("Kingdoms cannot do what ");
        message.append(refused);
        message.append(
            " asks yet. This start takes only --game, --game-dir, --skip-intro, --mute and "
            "--preferences-file."
        );
        write_problem(message);
        return 2;
    }
    Launch launch;
    launch.folder = facts.folder;
    return run(launch);
}

} // namespace oa::kingdoms::app
