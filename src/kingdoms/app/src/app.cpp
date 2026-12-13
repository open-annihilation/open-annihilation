// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms behind the shell's game hooks. The start refuses an option it
// cannot honour, mounts the archives, opens the main menu, draws its
// background picture, its controls and the pointer's cursor into the 16-bit
// frame and presents that frame in a window through the shell's renderer
// host, frame after frame, until the window closes, Exit is clicked or the
// frames asked for are drawn; without a window it draws one frame, or the
// frames asked for. The pointer and keys reach the menu from the window, or
// from the file --input-events names. It says what it cannot do yet.

#include "oa/kingdoms/app/start.hpp"

#include "input_script.hpp"
#include "menu_controls.hpp"
#include "menu_input.hpp"
#include "run_frames.hpp"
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
#include "oa/platform/system.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include <algorithm>
#include <array>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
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
    /// The steps of the input file, and the next one to give.
    InputScript script{};
    std::size_t next_step{0};

    std::unique_ptr<oa::AssetStore> store{};
    std::size_t archives_mounted{0};
    oa::kingdoms::ui::shell::OpenedScreen screen{};
    /// The 16-bit frame that is presented: the menu with the cursor over it.
    std::optional<Frame> frame{};
    /// The background alone, which each drawing of the menu starts from.
    std::optional<Frame> background_frame{};
    /// The background with the controls as they are now, without the cursor.
    std::optional<Frame> composed{};
    /// The screen's first control, as the file gives it.
    oa::formats::gui::Widget root{};
    /// The picture files and fonts read so far.
    PictureCache pictures{};
    /// The menu's controls as window records, and what input does to them.
    std::unique_ptr<MenuInput> menu{};
    /// What clicks did, waiting for standard output.
    std::vector<std::string> pending{};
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

/// Draws the menu as it is now into `composed`: the background, then the
/// controls in the states the pointer left them in, the help line showing
/// its text.
bool compose_menu(Runtime& runtime) {
    oa::formats::gui::Widget shown = runtime.root;
    for (std::size_t index = 0; index < shown.children.size(); ++index)
        shown.children[index].state = runtime.menu->state(index);
    if (runtime.menu->help_line() < shown.children.size()) {
        auto& line = shown.children[runtime.menu->help_line()];
        if (line.state >= 0) {
            const auto state = static_cast<std::size_t>(line.state);
            if (line.texts.size() <= state)
                line.texts.resize(state + 1);
            // The help line breaks its text into lines to fit.
            line.texts[state].alignment = caption_style::wrapped;
            line.texts[state].text.text = runtime.menu->help_text();
            line.texts[state].text.length = static_cast<int32_t>(runtime.menu->help_text().size());
        }
    }
    runtime.composed = *runtime.background_frame;
    auto drawn = draw_controls(*runtime.store, shown, *runtime.composed, runtime.pictures);
    if (!drawn.problem.empty()) {
        fail(runtime, std::move(drawn.problem));
        return false;
    }
    return true;
}

/// Puts the menu with the cursor at the pointer into the presented frame.
bool draw_pointer(Runtime& runtime) {
    runtime.frame = *runtime.composed;
    std::string problem = draw_cursor(
        *runtime.store,
        *runtime.frame,
        runtime.menu->pointer_x(),
        runtime.menu->pointer_y(),
        runtime.pictures
    );
    if (!problem.empty()) {
        fail(runtime, std::move(problem));
        return false;
    }
    runtime.changed = true;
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
    runtime.background_frame = *runtime.frame;
    runtime.root = decoded.value->roots.front();
    auto drawn = draw_controls(*runtime.store, runtime.root, *runtime.frame, runtime.pictures);
    if (!drawn.problem.empty()) {
        fail(runtime, std::move(drawn.problem));
        return false;
    }
    runtime.controls = std::move(drawn.lines);
    runtime.composed = *runtime.frame;
    runtime.menu = std::make_unique<MenuInput>(runtime.root);
    if (!draw_pointer(runtime))
        return false;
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

/// The menu's event for a device event of a run without a window, whose
/// points are in the game's space; false for one the menu does not take.
bool headless_event(
    Runtime& runtime, const oa::app::automation::InputEvent& event, MenuEvent& made
) {
    namespace automation = oa::app::automation;
    if (event.has_point && event.space != automation::PointSpace::game) {
        fail(runtime, "A run without a window takes points in the game's space only.");
        return false;
    }
    made.x = event.has_point ? event.x : runtime.menu->pointer_x();
    made.y = event.has_point ? event.y : runtime.menu->pointer_y();
    switch (event.kind) {
    case automation::InputKind::pointer_move:
        made.kind = MenuEvent::Kind::move;
        return true;
    case automation::InputKind::button_down:
    case automation::InputKind::button_up:
        made.kind = event.kind == automation::InputKind::button_down ? MenuEvent::Kind::press
                                                                     : MenuEvent::Kind::release;
        return event.button == automation::PointerButton::left;
    case automation::InputKind::key_down:
    case automation::InputKind::key_up:
        if (event.keycode == 0) {
            fail(runtime, "A key of a run without a window needs its keycode.");
            return false;
        }
        made.kind = event.kind == automation::InputKind::key_down ? MenuEvent::Kind::key
                                                                  : MenuEvent::Kind::key_up;
        made.key = menu_key(event.keycode);
        return made.key != 0;
    default:
        return false;
    }
}

bool receive_input(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    if (!another_frame(runtime.frame_limit, runtime.frames_drawn, runtime.window != nullptr))
        return false;
    std::vector<MenuEvent> events;
    // The input file's step for the frame about to be drawn.
    if (runtime.next_step < runtime.script.steps.size() &&
        runtime.script.steps[runtime.next_step].frame == runtime.frames_drawn + 1) {
        const InputStep& step = runtime.script.steps[runtime.next_step++];
        if (runtime.window) {
            std::string problem = runtime.window->push(step.events);
            if (!problem.empty()) {
                fail(runtime, std::move(problem));
                runtime.failed = true;
                return false;
            }
        } else {
            for (const auto& event : step.events) {
                MenuEvent made;
                if (headless_event(runtime, event, made))
                    events.push_back(made);
                else if (!runtime.problem.empty()) {
                    runtime.failed = true;
                    return false;
                }
            }
        }
    }
    const bool open = !runtime.window || runtime.window->pump(kFrameWaitMs, events);
    const int32_t x = runtime.menu->pointer_x();
    const int32_t y = runtime.menu->pointer_y();
    bool changed = false;
    for (const MenuEvent& event : events) {
        changed = runtime.menu->handle(event) || changed;
        for (std::string& line : runtime.menu->take_reports())
            runtime.pending.push_back(std::move(line));
        if (runtime.menu->quit())
            break;
    }
    if (changed && !compose_menu(runtime)) {
        runtime.failed = true;
        return false;
    }
    if ((changed || x != runtime.menu->pointer_x() || y != runtime.menu->pointer_y()) &&
        !draw_pointer(runtime)) {
        runtime.failed = true;
        return false;
    }
    return open && !runtime.menu->quit();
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
              << "The main menu shows its background picture, its controls and the pointer. "
                 "Options and Exit show themselves pressed while held, the help line names the "
                 "control under the pointer, and Exit ends the game. It plays no movie, and its "
                 "other buttons open nothing.\n";
    if (runtime.window)
        std::cout << "The frame is presented in the window.\n";
    else
        std::cout << "The frame is not presented: this run has no window.\n";
    std::cout << "No skirmish, campaign, saved game, sound or network game can be started.\n"
              << std::flush;
}

/// Writes what clicks did since the last frame.
void write_pending(Runtime& runtime) {
    for (const std::string& line : runtime.pending)
        std::cout << line << '\n';
    std::cout << std::flush;
    runtime.pending.clear();
}

void produce_frame(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    if (!runtime.reported) {
        write_report(runtime);
        runtime.reported = true;
    }
    write_pending(runtime);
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
    // Exit clicked before the first frame still reports the menu it reached.
    if (!runtime.reported && runtime.menu && runtime.menu->quit()) {
        write_report(runtime);
        runtime.reported = true;
    }
    if (runtime.reported)
        write_pending(runtime);
    if (runtime.window)
        runtime.window->close();
    // A window's snapshot is taken on the last of the frames asked for; a
    // run that ended before it writes none, and says so.
    if (runtime.window && runtime.reported && !runtime.snapshot.empty() && runtime.frame_limit &&
        runtime.frames_drawn < *runtime.frame_limit)
        std::cout << "The run ended after " << runtime.frames_drawn << " of "
                  << *runtime.frame_limit << " frames: no snapshot is written.\n"
                  << std::flush;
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
    if (!launch.input_events.empty()) {
        std::ifstream file(launch.input_events, std::ios::binary);
        if (!file) {
            write_problem(
                "The input file " + oa::platform::path_to_utf8(launch.input_events) +
                " could not be read."
            );
            return 1;
        }
        const std::string text{
            std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()
        };
        runtime.script = read_input_script(text);
        if (!runtime.script.problem.empty()) {
            write_problem(runtime.script.problem);
            return 1;
        }
    }
    if (runtime.folder.empty()) {
        if (const auto named = oa::platform::environment_value("OA_KINGDOMS_GAME_DIR"))
            runtime.folder = *named;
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

constexpr std::array<std::string_view, 9> kHonouredOptions{
    "--game",
    "--game-dir",
    "--skip-intro",
    "--mute",
    "--preferences-file",
    "--headless-check",
    "--frames",
    "--snapshot",
    "--input-events",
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
            "--preferences-file, --headless-check, --frames, --snapshot and --input-events."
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
    launch.input_events = facts.input_events;
    return run(launch);
}

} // namespace oa::kingdoms::app
