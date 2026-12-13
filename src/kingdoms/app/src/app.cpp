// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms behind the shell's game hooks. The start refuses an option it
// cannot honour, mounts the archives, opens the main menu, draws its
// background picture and its controls as they rest into the 16-bit frame
// and presents that frame in a
// window through the shell's renderer host, frame after frame, until the
// window closes or the frames asked for are drawn; without a window it draws
// one frame, or the frames asked for. It says what it cannot do yet.

#include "oa/kingdoms/app/start.hpp"

#include "run_frames.hpp"
#include "menu_controls.hpp"
#include "window.hpp"

#include "oa/app/shell/game_hooks.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/jpeg.hpp"
#include "oa/formats/tsf.hpp"
#include "oa/kingdoms/app/extension.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/ui/shell.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences/identity.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include <algorithm>
#include <array>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

namespace {

namespace output = oa::kingdoms::present::output;
using oa::kingdoms::present::surface::Frame;

/// The folder the main menu's picture list is read from.
constexpr std::string_view kPictureFolder = "anims/";

/// The longest wait for the window's events between two frames, in
/// milliseconds: about sixty frames a second.
constexpr uint32_t kFrameWaitMs = 16;

struct Runtime {
    std::filesystem::path folder{};
    bool headless{false};
    std::filesystem::path snapshot{};
    std::optional<std::size_t> frame_limit{};

    std::unique_ptr<oa::AssetStore> store{};
    std::size_t archives_mounted{0};
    oa::kingdoms::ui::shell::OpenedScreen screen{};
    /// The 16-bit frame the screen is drawn into.
    std::optional<Frame> frame{};
    /// The picture file the background was drawn from.
    std::string background{};
    /// One line for each of the menu's controls: what it is and what of it
    /// is drawn.
    std::vector<std::string> controls{};
    std::unique_ptr<Window> window{};
    std::string problem{};
    std::size_t frames_drawn{0};
    bool changed{true};
    bool reported{false};
    bool failed{false};
};

void fail(Runtime& runtime, std::string problem) {
    runtime.problem = std::move(problem);
}

[[nodiscard]] bool jpeg_name(std::string_view name) noexcept {
    return name.size() >= 4 && same_name(name.substr(name.size() - 4), ".jpg");
}

/// Draws one layer's picture into the frame with its first pixel at (x, y).
bool draw_layer(
    Runtime& runtime,
    const oa::formats::tsf::Layer& layer,
    std::string_view list,
    int32_t x,
    int32_t y
) {
    const std::string file =
        std::string(list.substr(0, list.find_last_of("/\\") + 1)) + layer.filename;
    if (layer.anchor_x != 0 || layer.anchor_y != 0) {
        fail(runtime, "The picture " + file + " is placed by an anchor, which is not implemented.");
        return false;
    }
    if (!jpeg_name(layer.filename)) {
        fail(runtime, "Only JPEG pictures are drawn, and " + file + " is not one.");
        return false;
    }
    const auto bytes = runtime.store->read_if_present(file);
    if (!bytes) {
        fail(runtime, "The picture " + file + " is not in this installation.");
        return false;
    }
    const auto decoded = oa::formats::jpeg::decode(bytes->bytes);
    if (decoded.error != oa::formats::jpeg::Error::none || decoded.picture.color_components != 3) {
        fail(runtime, "The picture " + file + " could not be read as a colour picture.");
        return false;
    }
    const auto& rgb = decoded.picture;
    Frame picture(static_cast<int32_t>(rgb.width), static_cast<int32_t>(rgb.height));
    output::store_picture(
        rgb.pixels.data(),
        static_cast<int32_t>(rgb.width),
        static_cast<int32_t>(rgb.height),
        static_cast<int32_t>(rgb.bytes_per_row),
        picture
    );
    output::draw_picture(*runtime.frame, picture, x, y);
    runtime.background = file;
    return true;
}

/// Draws the picture the screen's first control names for the state it
/// opens in: one frame of a sequence in a picture list, each of its layers.
bool draw_background(Runtime& runtime, const oa::formats::gui::Widget& root) {
    if (root.state < 0 || static_cast<std::size_t>(root.state) >= root.frames.size()) {
        fail(runtime, "The main menu names no background picture.");
        return false;
    }
    const oa::formats::gui::Frame& named = root.frames[static_cast<std::size_t>(root.state)];
    const std::string list = std::string(kPictureFolder) + named.gaf.text;
    const auto text = runtime.store->read_if_present(list);
    if (!text) {
        fail(runtime, "The picture list " + list + " is not in this installation.");
        return false;
    }
    const auto parsed = oa::formats::tsf::parse(
        std::string_view(reinterpret_cast<const char*>(text->bytes.data()), text->bytes.size())
    );
    if (!parsed.ok()) {
        fail(runtime, "The picture list " + list + " could not be read.");
        return false;
    }
    const auto sequence = std::find_if(
        parsed.sequences.begin(),
        parsed.sequences.end(),
        [&](const oa::formats::tsf::Sequence& each) {
            return same_name(each.name, named.sequence.text);
        }
    );
    if (sequence == parsed.sequences.end() || named.frame < 0 ||
        static_cast<std::size_t>(named.frame) >= sequence->frames.size() ||
        sequence->frames[static_cast<std::size_t>(named.frame)].layers.empty()) {
        fail(runtime, "The picture list " + list + " does not hold the main menu's picture.");
        return false;
    }
    for (const auto& layer : sequence->frames[static_cast<std::size_t>(named.frame)].layers)
        if (!draw_layer(runtime, layer, list, root.x, root.y))
            return false;
    return true;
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
    runtime.frame.emplace(runtime.screen.width, runtime.screen.height);
    if (!draw_background(runtime, decoded.value->roots.front()))
        return false;
    auto drawn = draw_controls(*runtime.store, decoded.value->roots.front(), *runtime.frame);
    if (!drawn.problem.empty()) {
        fail(runtime, std::move(drawn.problem));
        return false;
    }
    runtime.controls = std::move(drawn.lines);
    if (!runtime.headless) {
        runtime.window = std::make_unique<Window>();
        runtime.window->open(
            std::string(oa::platform::kingdoms().name).c_str(),
            runtime.screen.width,
            runtime.screen.height
        );
    }
    return true;
}

bool receive_input(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    if (!another_frame(runtime.frame_limit, runtime.frames_drawn, runtime.window != nullptr))
        return false;
    return !runtime.window || runtime.window->pump(kFrameWaitMs);
}

bool step_game(void*) {
    return true;
}

void write_report(const Runtime& runtime) {
    std::cout << oa::platform::kingdoms().name << '\n'
              << "Archives mounted: " << runtime.archives_mounted << '\n';
    oa::kingdoms::ui::shell::write_menu(std::cout, runtime.screen);
    std::cout << "Background: " << runtime.background << ", " << runtime.frame->width() << 'x'
              << runtime.frame->height() << '\n';
    for (const std::string& line : runtime.controls)
        std::cout << line << '\n';
    std::cout << "The intro is not played.\n"
              << "The main menu shows its background picture and its controls as they rest. It "
                 "plays no movie, shows no pointer, and its buttons do not open a game.\n";
    if (runtime.window)
        std::cout << "The frame is presented in the window.\n";
    else
        std::cout << "The frame is not presented: this run has no window.\n";
    std::cout << "No skirmish, campaign, saved game, sound or network game can be started.\n"
              << std::flush;
}

void produce_frame(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    if (!runtime.reported) {
        write_report(runtime);
        runtime.reported = true;
    }
    ++runtime.frames_drawn;
    if (runtime.window) {
        // A window's snapshot is read back on the last of the frames asked
        // for, which a run with a window and a snapshot is always given.
        const bool last = runtime.frames_drawn == runtime.frame_limit;
        const std::filesystem::path* snapshot =
            runtime.snapshot.empty() ? nullptr : &runtime.snapshot;
        runtime.window->present(*runtime.frame, runtime.changed, last ? snapshot : nullptr);
        runtime.changed = false;
    }
}

void shutdown_game(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    if (runtime.window)
        runtime.window->close();
    // A run without a window writes the frame it ends on in the window's
    // colours.
    if (runtime.headless && runtime.reported && !runtime.snapshot.empty()) {
        if (!output::write_snapshot(runtime.snapshot, *runtime.frame)) {
            fail(
                runtime,
                "The snapshot could not be written to " +
                    oa::platform::path_to_utf8(runtime.snapshot) + "."
            );
            runtime.failed = true;
        }
    }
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
    hooks.shutdown = shutdown_game;

    oa::app::GameSession session;
    if (session.start(hooks))
        session.drive();
}

int started(const Launch& launch) {
    Runtime runtime;
    runtime.folder = launch.folder;
    runtime.headless = launch.headless;
    runtime.snapshot = launch.snapshot;
    runtime.frame_limit = launch.frame_limit;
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
    else {
        // Active for this menu run. An empty registration leaves the printed report unchanged.
        [[maybe_unused]] const RunningExtensions online;
        open_menu(runtime);
    }
    if (!runtime.reported || runtime.failed) {
        write_problem(
            runtime.problem.empty() ? "Kingdoms did not reach the main menu." : runtime.problem
        );
        return 1;
    }
    return 0;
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

constexpr std::array<std::string_view, 8> kHonouredOptions{
    "--game",
    "--game-dir",
    "--skip-intro",
    "--mute",
    "--preferences-file",
    "--headless-check",
    "--frames",
    "--snapshot",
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
            " asks yet. This start takes only --game, --game-dir, --skip-intro, --mute, "
            "--preferences-file, --headless-check, --frames and --snapshot."
        );
        write_problem(message);
        return 2;
    }
    if (facts.frame_limit && *facts.frame_limit == 0) {
        write_problem("Kingdoms draws at least one frame: --frames 0 asks for none.");
        return 2;
    }
    if (!facts.headless && !facts.snapshot.empty() && !facts.frame_limit) {
        write_problem(
            "Kingdoms takes a snapshot of its window on the last of the frames --frames asks "
            "for: give --frames, or --headless-check."
        );
        return 2;
    }
    Launch launch;
    launch.folder = facts.folder;
    launch.headless = facts.headless;
    launch.snapshot = facts.snapshot;
    launch.frame_limit = facts.frame_limit;
    return run(launch);
}

} // namespace oa::kingdoms::app
