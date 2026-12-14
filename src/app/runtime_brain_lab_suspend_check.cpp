// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// --check-brain-lab's part for Stop on errors. A brain that errors at line
// 14 on ticks 40 and 70 is seated against the built-in player. A run to a
// tick stops at tick 40 with the brain suspended: the editor opens at line
// 14 with the error's words beside it, the gutter marked, the error and its
// traceback listed over the lines and the status line naming it, and the
// match pauses. Continue lets the brain play on until its error at tick 70
// stops the match again; Reload and continue saves the line mended in the
// editor and reloads it, start receiving the count save kept, and the seat
// plays on counting from there. The match replayed to a tick it passed runs
// past both suspends and reaches the digest it had; replayed to tick 70 it
// stops there again, and Continue then drops the reload made there. Let the
// engine play hands the seat back, and the match reaches the digest a
// match with Stop on errors off reaches, whose seat is handed back at once.
// Two seats erring in one tick are both listed, a choice acts on the row
// chosen, and Resume continues the other. An endless loop suspends at its
// line too.

#include "oa/app/runtime.hpp"

#include "brain_lab_state.hpp"
#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab_editor.hpp"
#include "oa/app/brain_lab_panels.hpp"
#include "oa/app/brain_lab_streams.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/ui/frontend_renderer.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa_layer.hpp"
#include "oa_layer_check.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <vector>

namespace oa::app {
namespace {

namespace fs = std::filesystem;
namespace renderer = oa::ui::frontend_renderer;

/// The frames the check waits for the match to start after START.
constexpr int kStartFrames = 240;
/// The frames the check waits for a run to a tick to stop.
constexpr int kRunFrames = 600;

/// The brain that errors: it counts its turns, keeps the count through save
/// and start, and on ticks 40 and 70 indexes a nil value on line 14.
constexpr std::string_view kErringManifest = R"(oabrain: 1
id: erring
name: "Error example"
version: "1.0"
author:
  name: "Brain Lab check"
description: "Counts its turns and errors on ticks 40 and 70."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: calm
    name: "Calm"
    difficulty: easy
)";
constexpr std::string_view kErringScript = R"(local hooks = {}
local count = 0
local broken = nil
function hooks.start(game, me, saved)
  if saved ~= nil then
    count = saved.count
    print("erring resumes at " .. count)
  end
end
function hooks.onTick(tick)
  count = count + 1
  if tick == 40 or tick == 70 then
    print("erring fails at " .. tick .. " count " .. count)
    return broken.field
  end
  if tick == 100 then
    print("erring counts " .. count)
  end
end
function hooks.save()
  return { count = count }
end
return hooks
)";
/// The erring brain's error: its line and its words.
constexpr int32_t kErringLine = 14;
constexpr std::string_view kErringWords = "attempt to index a nil value";
/// The ticks it errors on.
constexpr uint32_t kFirstError = 40;
constexpr uint32_t kSecondError = 70;
/// The line the check mends it with in the editor.
constexpr std::string_view kMended = "    return nil";

/// The brain that loops without end on tick 30, on line 3.
constexpr std::string_view kLooperManifest = R"(oabrain: 1
id: looper
name: "Endless loop example"
version: "1.0"
author:
  name: "Brain Lab check"
description: "Loops without end on tick 30."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: calm
    name: "Calm"
    difficulty: easy
)";
constexpr std::string_view kLooperScript = R"(local hooks = {}
function hooks.onTick(tick)
  while tick == 30 do local turned = math.sin(tick) end
end
return hooks
)";

/// How far a pixel of an error's mark may lie from the danger colour in each
/// channel: a blend just short of whole.
constexpr int kNearColour = 3;

/// Throws when a step of the check failed.
///
/// @param ok the step held
/// @param what the step
void require(bool ok, std::string_view what) {
    if (!ok)
        throw std::runtime_error("brain lab check: " + std::string(what));
}

/// Writes a brain's two files into its folder.
///
/// @param folder the brain's folder
/// @param manifest its oabrain.yaml
/// @param script its brain.lua
void write_brain(const fs::path& folder, std::string_view manifest, std::string_view script) {
    std::error_code made;
    fs::create_directories(folder, made);
    require(!made, "the check cannot make " + oa::platform::path_to_utf8(folder));
    std::ofstream manifest_file(folder / "oabrain.yaml", std::ios::binary | std::ios::trunc);
    manifest_file << manifest;
    std::ofstream script_file(folder / "brain.lua", std::ios::binary | std::ios::trunc);
    script_file << script;
    require(manifest_file.good() && script_file.good(), "the check cannot write a brain");
}

/// Counts the pixels of a frame's rectangle near a colour.
///
/// @param frame the frame
/// @param left the rectangle's left, in the frame's pixels
/// @param top its top
/// @param right the pixel after its right edge
/// @param bottom the row under its bottom edge
/// @param ink the colour
/// @return how many lie within kNearColour of it in every channel
std::size_t near_pixels(
    const renderer::Surface& frame,
    int32_t left,
    int32_t top,
    int32_t right,
    int32_t bottom,
    oa::ui::kit::Colour ink
) {
    std::size_t count = 0;
    left = std::max(left, int32_t{0});
    top = std::max(top, int32_t{0});
    right = std::min(right, static_cast<int32_t>(frame.width));
    bottom = std::min(bottom, static_cast<int32_t>(frame.height));
    for (int32_t y = top; y < bottom; ++y)
        for (int32_t x = left; x < right; ++x) {
            const std::size_t at =
                (static_cast<std::size_t>(y) * frame.width + static_cast<std::size_t>(x)) * 3;
            if (std::abs(frame.rgb[at] - ink.r) <= kNearColour &&
                std::abs(frame.rgb[at + 1] - ink.g) <= kNearColour &&
                std::abs(frame.rgb[at + 2] - ink.b) <= kNearColour)
                ++count;
        }
    return count;
}

} // namespace

void Runtime::check_brain_lab_suspends(const BrainLabSetup& base, const std::string& panels) {
    bool running = true;
    const auto frame = [&] {
        run_frame(running);
        require(running, "a frame ended the run");
    };
    const auto frames = [&](int count) {
        for (int index = 0; index < count; ++index)
            frame();
    };
    const auto named = [this](std::string_view name) -> std::optional<AutomationControl> {
        std::vector<AutomationControl> controls;
        oa_layer().automation_controls(controls);
        for (const AutomationControl& control : controls)
            if (control.name == name && control.visible && control.window_width > 0 &&
                control.window_height > 0)
                return control;
        return std::nullopt;
    };
    const auto click_named = [&](std::string_view name) {
        const std::optional<AutomationControl> control = named(name);
        require(control.has_value(), std::string(name) + " is not shown");
        for (const SDL_EventType type :
             {SDL_EVENT_MOUSE_MOTION, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
            SDL_Event event = window_pointer_event(
                sdl_.window,
                sdl_.renderer,
                type,
                {control->window_x + control->window_width / 2,
                 control->window_y + control->window_height / 2},
                type == SDL_EVENT_MOUSE_MOTION ? 0 : SDL_BUTTON_LEFT
            );
            bool going = true;
            dispatch_event(event, going);
            require(going, "a click ended the run");
        }
        frame();
    };
    const auto capture = [&] {
        renderer::Surface presented;
        capture_frame_ = &presented;
        render();
        capture_frame_ = nullptr;
        return presented;
    };
    const auto snapshot = [&](std::string_view word) {
        if (options_.snapshot.empty())
            return;
        const renderer::Surface presented = capture();
        const fs::path stem = options_.snapshot.parent_path() / options_.snapshot.stem();
        write_ppm(fs::path(stem) += "-" + std::string(word) + ".ppm", presented);
    };
    const auto window_of = [&](int width, int height) {
        require(
            SDL_SetWindowSize(sdl_.window, width, height) && SDL_SyncWindow(sdl_.window),
            "the window did not take " + std::to_string(width) + 'x' + std::to_string(height)
        );
        apply_output_mode();
        frames(2);
    };
    const auto moving = [&] { return brain_lab_state().run_to || brain_lab_state().replay_due; };
    // Runs toward a tick, a frame at a time, until the run stops: there, or
    // at a suspend.
    const auto run_toward = [&](uint32_t stop_at) {
        require(
            run_brain_lab_to(stop_at).empty(), "the run to " + std::to_string(stop_at) + " refused"
        );
        for (int index = 0; index < kRunFrames && moving(); ++index)
            frame();
        require(!moving(), "the run to " + std::to_string(stop_at) + " did not stop");
        frame();
        return match_->state().game.tick;
    };
    const auto start = [&](const BrainLabSetup& setup, std::string_view what) {
        load(Screen::main_menu);
        frames(2);
        start_brain_lab_when_free(setup);
        for (int index = 0; index < kStartFrames && !brain_lab_running(); ++index)
            frame();
        require(brain_lab_running(), std::string(what) + " did not start: " + status_);
        // The editor reads the brain's files as the check last wrote them.
        watch_brain_lab_folders(true);
        frames(2);
    };
    const auto prints = [&](uint8_t seat) {
        std::vector<std::string> texts;
        for (const BrainLabLine* line : brain_lab_state().streams.lines(
                 static_cast<BrainLabSeats>(1U << seat),
                 brain_lab_kind_bit(BrainLabLineKind::print),
                 0,
                 64
             ))
            texts.push_back(line->text);
        return texts;
    };
    // The number a print that starts with some words ends with.
    const auto printed_number = [&](uint8_t seat, std::string_view words) -> std::optional<long> {
        std::optional<long> found;
        for (const std::string& text : prints(seat))
            if (text.rfind(words, 0) == 0)
                found = std::strtol(text.c_str() + words.size(), nullptr, 10);
        return found;
    };
    const auto choices_of = [&](uint8_t seat) {
        std::size_t count = 0;
        for (const BrainLabChoice& choice : brain_lab_state().choices)
            count += choice.seat == seat ? 1 : 0;
        return count;
    };
    BrainLabState& state = brain_lab_state();
    const BrainLabEditor& editor = state.editor;
    const auto stop_lines = [&](uint8_t seat) {
        std::size_t count = 0;
        for (const BrainLabLine* line : state.streams.lines(
                 static_cast<BrainLabSeats>(1U << seat),
                 brain_lab_kind_bit(BrainLabLineKind::stop),
                 0,
                 64
             ))
            count += !line->traceback && line->text.find(kErringWords) != std::string::npos;
        return count;
    };

    const fs::path erring = user_folder() / "brain-lab-check" / "erring";
    const fs::path looper = user_folder() / "brain-lab-check" / "looper";
    write_brain(erring, kErringManifest, kErringScript);
    write_brain(looper, kLooperManifest, kLooperScript);

    // Stop on errors is on unless the person turns it off, and kept so.
    stop_brain_lab_on_errors(true);
    require(
        brain_lab_stops_on_errors() &&
            preference_values_.find("open-annihilation.brain-lab.stop-on-errors") ==
                preference_values_.end(),
        "Stop on errors is not on"
    );
    BrainLabSetup setup = base;
    setup.seats[0].brain = oa::platform::path_to_utf8(erring);
    start(setup, "the erring match");
    window_of(1920, 1080);

    // A run to tick 200 stops at tick 40, the brain suspended at its error.
    uint32_t stopped = run_toward(200);
    require(
        stopped == kFirstError && brain_lab_paused() && state.suspend_stops == 1 &&
            oa::sim::brains::brain_suspended(*match_, 0) &&
            oa::sim::brains::brain_seated(*match_, 0),
        "the run did not stop with the brain suspended at tick " + std::to_string(kFirstError) +
            " but at " + std::to_string(stopped)
    );
    const BrainLabBuffer* shown = brain_lab_current(editor);
    require(
        brain_lab_editor_shown() && editor.folder == erring && shown != nullptr &&
            shown->path == "brain.lua" &&
            shown->area.caret.line + 1 == static_cast<std::size_t>(kErringLine) && !editor.focused,
        "the error did not open the editor at brain.lua line " + std::to_string(kErringLine)
    );
    require(
        editor.errors.size() == 1 && editor.errors[0].seat == 0 &&
            editor.errors[0].tick == kFirstError && editor.errors[0].path == "brain.lua" &&
            editor.errors[0].line == kErringLine &&
            editor.errors[0].message.find(kErringWords) != std::string::npos,
        "the editor does not list the error"
    );
    const std::string stopped_by = "Stopped at tick " + std::to_string(kFirstError) +
                                   " by an error: brain.lua:" + std::to_string(kErringLine) + ": " +
                                   std::string(kErringWords);
    require(
        editor.status.rfind(stopped_by, 0) == 0 && editor.status_mistake,
        "the status line reads " + editor.status
    );
    require(
        named(panels + "editor.error.1").has_value() &&
            named(panels + "editor.error.1")->text == "brain.lua:" + std::to_string(kErringLine) &&
            named(panels + "editor.error.1.1").has_value() &&
            named(panels + "editor.error.1.1")->text == "brain.lua:" + std::to_string(kErringLine),
        "the error and its traceback are not listed over the lines"
    );
    require(
        named(panels + "editor.reload-continue").has_value() &&
            named(panels + "editor.continue").has_value() &&
            named(panels + "editor.engine").has_value(),
        "the choices are not shown"
    );
    const BrainLabSeatTotals waiting = state.streams.totals(0);
    require(waiting.suspended && !waiting.stopped, "the seat bar does not mark the suspend");
    require(
        std::any_of(
            state.streams.marks().begin(),
            state.streams.marks().end(),
            [](const BrainLabMark& mark) {
                return mark.kind == BrainLabMarkKind::suspend && mark.tick == kFirstError &&
                       mark.seat == 0;
            }
        ),
        "the timeline does not mark the suspend"
    );
    require(stop_lines(0) == 1, "the console's Stops do not hold the error once");
    // The error's line in the frame: its words' box beside it and its mark
    // in the gutter, in the danger colour.
    {
        const std::optional<AutomationControl> lines = named(panels + "editor.text");
        const std::optional<AutomationControl> row = named(panels + "editor.error.1");
        require(lines.has_value() && row.has_value(), "the editor's lines are not shown");
        const int32_t pitch = row->window_height;
        const std::size_t shown_row = brain_lab_shown_index(*shown, shown->area.caret.line) -
                                      brain_lab_shown_index(*shown, shown->area.top);
        const int32_t top = lines->window_y + static_cast<int32_t>(shown_row) * pitch;
        const renderer::Surface presented = capture();
        const std::size_t beside = near_pixels(
            presented,
            lines->window_x,
            top,
            lines->window_x + lines->window_width,
            top + pitch,
            oa::ui::kit::colour::danger
        );
        const std::size_t elsewhere = near_pixels(
                                          presented,
                                          lines->window_x,
                                          lines->window_y,
                                          lines->window_x + lines->window_width,
                                          lines->window_y + lines->window_height,
                                          oa::ui::kit::colour::danger
                                      ) -
                                      beside;
        // The gutter lies left of the fold marks, which lie left of the numbers.
        const int32_t point = std::max(pitch / brain_lab_panels::row_height, int32_t{1});
        const int32_t gutter_right = lines->window_x - brain_lab_panels::editor_fold_width * point;
        const std::size_t gutter = near_pixels(
            presented,
            gutter_right - brain_lab_panels::editor_gutter_width * point,
            top,
            gutter_right,
            top + pitch,
            oa::ui::kit::colour::danger
        );
        require(
            beside > 20 && gutter > 4 && elsewhere < beside,
            "the error's line is not marked: " + std::to_string(beside) + " beside it, " +
                std::to_string(gutter) + " in the gutter, " + std::to_string(elsewhere) +
                " elsewhere"
        );
    }
    snapshot("panels-suspended");
    std::cout << "brain lab check: an error suspended the brain at tick " << kFirstError
              << " with the editor at line " << kErringLine
              << ", its words beside it and the gutter marked\n";

    // Continue: the brain plays on with its code until it errors again.
    click_named(panels + "editor.continue");
    require(
        !oa::sim::brains::brain_suspended(*match_, 0) && editor.errors.empty() &&
            !brain_lab_paused() && !state.streams.totals(0).suspended,
        "Continue did not let the brain play on"
    );
    stopped = run_toward(200);
    require(
        stopped == kSecondError && state.suspend_stops == 2 &&
            oa::sim::brains::brain_suspended(*match_, 0) && editor.errors.size() == 1 &&
            editor.errors[0].tick == kSecondError,
        "the brain continued did not stop again at tick " + std::to_string(kSecondError) +
            " but at " + std::to_string(stopped)
    );
    const std::optional<long> failed_count = printed_number(0, "erring fails at 70 count ");
    require(failed_count.has_value(), "the brain did not print its count as it failed");
    std::cout << "brain lab check: Continue let the brain play on until it erred again at tick "
              << kSecondError << '\n';

    // Reload and continue, the line mended in the editor: the save writes
    // it, the reload seats it, start receives the count save kept, and the
    // brain plays on counting from there.
    {
        BrainLabBuffer* mending = brain_lab_current(brain_lab_state().editor);
        require(
            mending != nullptr &&
                mending->area.lines.size() > static_cast<std::size_t>(kErringLine),
            "the erring brain's file is not open"
        );
        mending->area.lines[static_cast<std::size_t>(kErringLine - 1)] = std::string(kMended);
        ++brain_lab_state().editor.revision;
    }
    click_named(panels + "editor.reload-continue");
    {
        std::ifstream saved(erring / "brain.lua", std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(saved), {}};
        require(text.find(kMended) != std::string::npos, "Reload and continue did not save");
    }
    require(
        !oa::sim::brains::brain_suspended(*match_, 0) &&
            oa::sim::brains::brain_seated(*match_, 0) && editor.errors.empty() &&
            !brain_lab_paused() && state.reloads.size() == 1 && state.reloads_made == 1 &&
            state.reloads[0].reload.tick == kSecondError,
        "Reload and continue did not reload the brain at tick " + std::to_string(kSecondError)
    );
    require(
        printed_number(0, "erring resumes at ") == failed_count,
        "start did not receive the count the failed brain's save kept"
    );
    stopped = run_toward(130);
    require(
        stopped == 130 && state.suspend_stops == 2 && oa::sim::brains::brain_seated(*match_, 0),
        "the mended brain stopped at tick " + std::to_string(stopped)
    );
    require(
        printed_number(0, "erring counts ") == *failed_count + (100 - kSecondError),
        "the mended brain did not count on from the kept count"
    );
    const uint64_t mended_digest = brain_lab_match_digest();
    snapshot("panels-reloaded");
    std::cout << "brain lab check: Reload and continue saved the mended line and the brain "
                 "played on with the count of "
              << *failed_count << " it kept\n";

    // Replayed to tick 120, the match runs past both suspends with the
    // choices made there, and reaches the digest it had at 130.
    {
        const uint64_t passed_before = state.suspends_passed;
        const uint32_t stops_before = state.suspend_stops;
        require(run_toward(120) == 120, "the replay to tick 120 stopped");
        require(
            state.suspends_passed == passed_before + 2 && state.suspend_stops == stops_before &&
                state.reloads_made == 1,
            "the replay did not run past both suspends with their choices"
        );
        require(run_toward(130) == 130, "the replay did not play on to tick 130");
        require(
            brain_lab_match_digest() == mended_digest,
            "the replay reached another digest at tick 130"
        );
    }
    std::cout << "brain lab check: a replay ran past both suspends with their choices and "
                 "reached the digest the match had\n";

    // Replayed to tick 70, the match stops at the suspend there again, and
    // Continue then makes the match go on another way: the reload made
    // there goes, and the brain plays on with its first code.
    {
        require(run_toward(kSecondError) == kSecondError, "the replay to tick 70 did not arrive");
        require(
            oa::sim::brains::brain_suspended(*match_, 0) && editor.errors.size() == 1 &&
                state.reloads.size() == 1 && state.reloads_made == 0,
            "the replay to tick 70 did not stop at the suspend there"
        );
        click_named(panels + "editor.continue");
        require(
            state.reloads.empty() && choices_of(0) == 2 &&
                !oa::sim::brains::brain_suspended(*match_, 0),
            "Continue in the replay did not drop the reload made there"
        );
        require(run_toward(130) == 130, "the match continued did not play on");
        require(
            printed_number(0, "erring counts ") == *failed_count + (100 - kSecondError),
            "the first code did not count on through the suspends"
        );
    }
    std::cout << "brain lab check: a replay to the suspend's tick stopped there again, and "
                 "Continue dropped the reload made there\n";

    // Let the engine play: the brain stops as a stop does, the engine plays
    // the seat on, and the match reaches the digest of one whose seat Stop
    // on errors off hands back at once.
    write_brain(erring, kErringManifest, kErringScript);
    restart_match();
    require(brain_lab_running(), "Restart did not play the erring setup again");
    watch_brain_lab_folders(true);
    frames(2);
    require(run_toward(200) == kFirstError, "the restarted match did not stop at its error");
    click_named(panels + "editor.engine");
    require(
        !oa::sim::brains::brain_seated(*match_, 0) && brain_seat_stopped_[0] &&
            brain_stop_tick_[0] == kFirstError && state.streams.totals(0).stopped &&
            !state.streams.totals(0).suspended && editor.errors.empty() && !brain_lab_paused(),
        "Let the engine play did not hand the seat back"
    );
    require(stop_lines(0) == 1, "the stop wrote the error's lines again");
    require(run_toward(120) == 120, "the engine's seat did not play on");
    const uint64_t engine_digest = brain_lab_match_digest();
    std::cout << "brain lab check: Let the engine play handed the seat to the engine at tick "
              << kFirstError << '\n';
    click_named(panels + "stop-on-errors");
    require(
        !brain_lab_stops_on_errors() && !named(panels + "stop-on-errors")->checked &&
            preference_values_["open-annihilation.brain-lab.stop-on-errors"] == "0",
        "Stop on errors did not turn off and keep itself"
    );
    restart_match();
    require(brain_lab_running(), "Restart did not play the erring setup again");
    frames(2);
    {
        const uint32_t stops_before = state.suspend_stops;
        require(run_toward(120) == 120, "the match with Stop on errors off stopped");
        require(
            state.suspend_stops == stops_before && !oa::sim::brains::brain_seated(*match_, 0) &&
                brain_seat_stopped_[0] && brain_stop_tick_[0] == kFirstError &&
                state.streams.totals(0).stopped && stop_lines(0) == 1,
            "Stop on errors off did not hand the seat back at once"
        );
        require(
            brain_lab_match_digest() == engine_digest,
            "Let the engine play reached another digest than Stop on errors off"
        );
    }
    click_named(panels + "stop-on-errors");
    require(
        brain_lab_stops_on_errors() &&
            preference_values_.find("open-annihilation.brain-lab.stop-on-errors") ==
                preference_values_.end(),
        "Stop on errors did not turn on again"
    );
    std::cout << "brain lab check: Stop on errors off handed the seat back at once, at the "
                 "digest Let the engine play reached\n";
    leave_match();

    // Two seats erring in one tick: both are listed; a choice acts on the
    // row chosen, and Resume continues the other.
    BrainLabSetup two = base;
    two.seats[0].brain = oa::platform::path_to_utf8(erring);
    two.seats[1].brain = oa::platform::path_to_utf8(erring);
    two.seats[1].level = "calm";
    start(two, "the two erring seats' match");
    window_of(1920, 1080);
    require(run_toward(200) == kFirstError, "the two seats did not stop at their error");
    require(
        editor.errors.size() == 2 && editor.errors[0].seat == 0 && editor.errors[1].seat == 1 &&
            oa::sim::brains::brain_suspended(*match_, 0) &&
            oa::sim::brains::brain_suspended(*match_, 1) &&
            named(panels + "editor.error.1").has_value() &&
            named(panels + "editor.error.2").has_value(),
        "the two seats' errors are not both listed"
    );
    snapshot("panels-suspended-two");
    click_named(panels + "editor.error.2");
    require(editor.error_chosen == 1, "a press on the second error did not choose it");
    click_named(panels + "editor.engine");
    require(
        !oa::sim::brains::brain_seated(*match_, 1) &&
            oa::sim::brains::brain_suspended(*match_, 0) && editor.errors.size() == 1 &&
            editor.errors[0].seat == 0 && brain_lab_paused(),
        "Let the engine play did not act on the second seat alone"
    );
    // Resume, and the clock's next ticks, as a frame's steps would play them.
    click_named(panels + "pause");
    require(!brain_lab_paused(), "Resume did not resume the match");
    for (int index = 0; index < 30 && match_->state().game.tick <= kFirstError; ++index) {
        std::ignore = run_granted_ticks(1, false);
        frame();
    }
    require(
        !oa::sim::brains::brain_suspended(*match_, 0) &&
            oa::sim::brains::brain_seated(*match_, 0) && editor.errors.empty() &&
            match_->state().game.tick > kFirstError,
        "Resume did not continue the first seat: tick " +
            std::to_string(match_->state().game.tick) + ", " +
            std::to_string(editor.errors.size()) + " listed"
    );
    std::cout << "brain lab check: two seats erring in one tick were both listed, and each "
                 "took its own choice\n";
    leave_match();

    // An endless loop suspends at its line.
    BrainLabSetup looping = base;
    looping.seats[0].brain = oa::platform::path_to_utf8(looper);
    start(looping, "the looping match");
    window_of(1920, 1080);
    require(run_toward(200) == 30, "the endless loop did not stop the match at tick 30");
    require(
        editor.errors.size() == 1 && editor.errors[0].line == 3 &&
            brain_lab_current(editor) != nullptr &&
            brain_lab_current(editor)->area.caret.line + 1 == 3 &&
            oa::sim::brains::brain_suspended(*match_, 0),
        "the endless loop did not suspend at line 3"
    );
    // The turn's real-time limit or its spent allowance, whichever comes first.
    require(
        editor.errors[0].message.find("ran for more than") != std::string::npos ||
            editor.errors[0].message.find("ran past its allowance") != std::string::npos,
        "the endless loop stopped for " + editor.errors[0].message
    );
    snapshot("panels-suspended-loop");
    std::cout << "brain lab check: an endless loop suspended at line 3: "
              << editor.errors[0].message << '\n';
    click_named(panels + "editor.continue");
    require(run_toward(60) == 60, "the looping brain continued did not play on");
    require(oa::sim::brains::brain_seated(*match_, 0), "the looping brain stopped");
    leave_match();
}

} // namespace oa::app
