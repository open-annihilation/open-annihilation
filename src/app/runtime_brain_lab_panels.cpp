// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Brain Lab panels over a windowed match: the seat bar, the clock, the
// console and the timeline (brain_lab_panels.hpp), a screen of the OA layer
// named brain-lab-panels laid over the battlefield. The panels are not
// modal: a press off them goes on to the match. Each seat's prints, stops
// and brain log reach the match's streams through the brain hooks, and each
// tick's end samples every seat. The clock pauses, steps one tick and runs
// to a tick through the match's own steps. A click on a unit shows it in
// the unit inspector, which each tick's end reads again
// (runtime_brain_lab_inspector.cpp). The editor shows a brain's files and
// takes the keys while its lines do (runtime_brain_lab_editor.cpp), and
// Reload brain reloads a brain whose files changed between two ticks
// (runtime_brain_lab_reload.cpp). Nothing
// here writes the match but its pause and those steps.

#include "oa/app/runtime.hpp"

#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab_editor.hpp"
#include "oa/app/brain_lab_panels.hpp"
#include "oa/app/brain_lab_streams.hpp"
#include "oa/app/brain_match.hpp"
#include "oa/base/float_precision.hpp"
#include "oa/core/game_state.h"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/sim/scenario/outcome.hpp"
#include "oa/ui/console/game_fields.hpp"
#include "oa/ui/console/hotkeys.hpp"
#include "oa/ui/hud/shared_views.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/text_area.hpp"
#include "brain_lab_state.hpp"
#include "oa_layer.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace kit = oa::ui::kit;
namespace panels = oa::app::brain_lab_panels;

/// The most ticks a run to a tick plays in one frame.
constexpr uint32_t kRunTicksAFrame = 600;
/// The real time a run to a tick may spend in one frame, so the window
/// keeps answering.
constexpr std::chrono::milliseconds kRunTimeAFrame{40};
/// The console lines one notch of the wheel scrolls.
constexpr int32_t kWheelLines = 3;
/// The most digits the run-to field takes.
constexpr std::size_t kRunDigits = 9;
/// The bytes of a palette entry: red, green, blue and a spare byte.
constexpr std::size_t kPaletteStride = 4;

// The words the panels show, in English; each passes through lab_word.

constexpr std::string_view kWholeMap = "Whole map";
constexpr std::string_view kMetal = "Metal";
constexpr std::string_view kEnergy = "Energy";
constexpr std::string_view kUnits = "Units";
constexpr std::string_view kArmy = "Army";
constexpr std::string_view kOrders = "Orders";
constexpr std::string_view kRefused = "Refused";
constexpr std::string_view kInstructions = "Instructions";
constexpr std::string_view kBank = "Bank";
constexpr std::string_view kLuaMemory = "Lua memory";
constexpr std::string_view kConsole = "Console";
constexpr std::string_view kTimeline = "Timeline";
constexpr std::string_view kPrints = "Prints";
constexpr std::string_view kCalls = "Calls";
constexpr std::string_view kSections = "Sections";
constexpr std::string_view kDraws = "Draws";
constexpr std::string_view kStops = "Stops";
constexpr std::string_view kDebug = "Debug";
constexpr std::string_view kAllSeats = "All seats";
constexpr std::string_view kPause = "Pause";
constexpr std::string_view kResume = "Resume";
constexpr std::string_view kStep = "Step";
constexpr std::string_view kRunToTick = "Run to tick";
constexpr std::string_view kRun = "Run";
constexpr std::string_view kTickLine = "Tick {tick}";
constexpr std::string_view kPaused = "Paused";
constexpr std::string_view kRunningTo = "Running to tick {tick}";
constexpr std::string_view kReplayingTo = "Replaying to tick {tick}";
constexpr std::string_view kBuiltIn = "Built-in";
constexpr std::string_view kEasy = "Easy";
constexpr std::string_view kMedium = "Medium";
constexpr std::string_view kHard = "Hard";
constexpr std::string_view kUnit = "Unit";
constexpr std::string_view kClose = "Close";
constexpr std::string_view kOwner = "Owner";
constexpr std::string_view kHealth = "Health";
constexpr std::string_view kBuilt = "Built";
constexpr std::string_view kPosition = "Position";
constexpr std::string_view kStance = "Stance";
constexpr std::string_view kFlags = "Flags";
constexpr std::string_view kOrderQueue = "Order queue";
constexpr std::string_view kSecondaryQueue = "Secondary queue";
constexpr std::string_view kPath = "Path";
constexpr std::string_view kSearching = "Searching for a route";
constexpr std::string_view kWeapons = "Weapons";
constexpr std::string_view kReload = "Reload";
constexpr std::string_view kTarget = "Target";
constexpr std::string_view kStockpile = "Stockpile";
constexpr std::string_view kOrdersGiven = "Orders given";
constexpr std::string_view kScriptThreads = "Script threads";
constexpr std::string_view kPieces = "Pieces";
constexpr std::string_view kNone = "None";
constexpr std::string_view kNoScript = "No script";
constexpr std::string_view kGone = "Gone at tick {tick}";
constexpr std::string_view kRunning = "Running";
constexpr std::string_view kSleeping = "Sleeping until tick {tick}";
constexpr std::string_view kTurning = "Waiting for {piece} to turn";
constexpr std::string_view kMoving = "Waiting for {piece} to move";
constexpr std::string_view kCalling = "Waiting for a script it called";
constexpr std::string_view kHidden = "hidden";
constexpr std::string_view kMore = "More not shown";
constexpr std::string_view kEditor = "Editor";
constexpr std::string_view kSave = "Save";
constexpr std::string_view kFind = "Find";
constexpr std::string_view kPrevious = "Previous";
constexpr std::string_view kNext = "Next";
constexpr std::string_view kNoFile = "No file is open.";
constexpr std::string_view kReloadBrain = "Reload brain";
constexpr std::string_view kChanged = "Changed by a reload at tick {tick}";

/// Returns one of the interface's words in the language shown.
///
/// @param english the word, in English
/// @return its translation, or the English
std::string lab_word(std::string_view english) {
    return std::string(oa::data::languages::interface_text(english));
}

/// Returns a text with `{tick}` replaced by a tick.
///
/// @param text the text
/// @param tick the tick
/// @return the text with the tick in it
std::string with_tick(std::string text, uint32_t tick) {
    constexpr std::string_view mark = "{tick}";
    const std::size_t at = text.find(mark);
    if (at != std::string::npos)
        text.replace(at, mark.size(), std::to_string(tick));
    return text;
}

/// Returns the panels' words in the language shown.
///
/// @return the words
panels::Words panel_words() {
    panels::Words words;
    words.whole_map = lab_word(kWholeMap);
    words.columns = {
        lab_word(kMetal),
        lab_word(kEnergy),
        lab_word(kUnits),
        lab_word(kArmy),
        lab_word(kOrders),
        lab_word(kRefused),
        lab_word(kInstructions),
        lab_word(kBank),
        lab_word(kLuaMemory)
    };
    words.console = lab_word(kConsole);
    words.timeline = lab_word(kTimeline);
    words.kinds = {
        lab_word(kPrints),
        lab_word(kCalls),
        lab_word(kOrders),
        lab_word(kRefused),
        lab_word(kSections),
        lab_word(kDraws),
        lab_word(kStops),
        lab_word(kDebug)
    };
    words.all_seats = lab_word(kAllSeats);
    words.pause = lab_word(kPause);
    words.resume = lab_word(kResume);
    words.step = lab_word(kStep);
    words.run_to = lab_word(kRunToTick);
    words.run = lab_word(kRun);
    words.graphs = {lab_word(kMetal), lab_word(kEnergy), lab_word(kUnits), lab_word(kInstructions)};
    BrainLabInspectorWords& inspector = words.inspector;
    inspector.inspector = lab_word(kUnit);
    inspector.close = lab_word(kClose);
    inspector.owner = lab_word(kOwner);
    inspector.health = lab_word(kHealth);
    inspector.built = lab_word(kBuilt);
    inspector.position = lab_word(kPosition);
    inspector.stance = lab_word(kStance);
    inspector.flags = lab_word(kFlags);
    inspector.orders = lab_word(kOrderQueue);
    inspector.secondary = lab_word(kSecondaryQueue);
    inspector.path = lab_word(kPath);
    inspector.searching = lab_word(kSearching);
    inspector.weapons = lab_word(kWeapons);
    inspector.reload = lab_word(kReload);
    inspector.target = lab_word(kTarget);
    inspector.stockpile = lab_word(kStockpile);
    inspector.brain_orders = lab_word(kOrdersGiven);
    inspector.threads = lab_word(kScriptThreads);
    inspector.pieces = lab_word(kPieces);
    inspector.none = lab_word(kNone);
    inspector.no_script = lab_word(kNoScript);
    inspector.gone = lab_word(kGone);
    inspector.running = lab_word(kRunning);
    inspector.sleeping = lab_word(kSleeping);
    inspector.turning = lab_word(kTurning);
    inspector.moving = lab_word(kMoving);
    inspector.calling = lab_word(kCalling);
    inspector.hidden = lab_word(kHidden);
    inspector.more = lab_word(kMore);
    words.editor = lab_word(kEditor);
    words.save = lab_word(kSave);
    words.find = lab_word(kFind);
    words.previous = lab_word(kPrevious);
    words.next = lab_word(kNext);
    words.no_file = lab_word(kNoFile);
    words.reload = lab_word(kReloadBrain);
    return words;
}

/// Returns the word of a built-in player's level.
///
/// @param level the level's id: easy, medium or hard
/// @return the word, in the language shown
std::string level_word(std::string_view level) {
    if (level == "easy")
        return lab_word(kEasy);
    if (level == "medium")
        return lab_word(kMedium);
    return lab_word(kHard);
}

/// Reads the digits of the run-to field as a tick.
///
/// @param digits the field's text
/// @param[out] tick the tick
/// @return false when the field is empty or not a tick
bool read_tick(std::string_view digits, uint32_t& tick) {
    if (digits.empty() || digits.size() > kRunDigits)
        return false;
    uint64_t value = 0;
    for (const char digit : digits) {
        if (digit < '0' || digit > '9')
            return false;
        value = value * 10 + static_cast<uint64_t>(digit - '0');
    }
    if (value > UINT32_MAX)
        return false;
    tick = static_cast<uint32_t>(value);
    return true;
}

} // namespace

/// The Brain Lab panels, a screen of the OA layer over the battlefield.
struct Runtime::BrainLabPanelsScreen final : LayerScreen {
    /// Makes the panels for one runtime.
    ///
    /// @param runtime the runtime
    explicit BrainLabPanelsScreen(Runtime& runtime) : runtime_(runtime), words_(panel_words()) {}

    /// Returns "brain-lab-panels".
    ///
    /// @return the name
    [[nodiscard]] std::string_view name() const override { return panels::screen_name; }

    /// The battlefield's size in the panels' points, at the chrome's scale.
    ///
    /// @param seen what the screen is placed on
    /// @return the width and the height; zero off a match
    [[nodiscard]] static kit::Point battlefield_points(const LayerView& seen) {
        if (!seen.match || seen.match_layout == nullptr)
            return {};
        const oa::ui::display_layout::MatchLayout& layout = *seen.match_layout;
        const int32_t percent = scale_percent(layout);
        if (layout.battlefield_width() <= 0 || layout.battlefield_height() <= 0)
            return {};
        const auto points_of = [percent](int pixels) {
            return static_cast<int32_t>(
                (static_cast<int64_t>(pixels) * 100 + percent / 2) / percent
            );
        };
        return {points_of(layout.battlefield_width()), points_of(layout.battlefield_height())};
    }

    /// The chrome's scale, in percent, 100 or more.
    ///
    /// @param layout the match's layout
    /// @return the scale
    [[nodiscard]] static int32_t scale_percent(const oa::ui::display_layout::MatchLayout& layout) {
        const double scale = layout.chrome_scale > 0.0 ? layout.chrome_scale : layout.scale;
        return std::max(static_cast<int32_t>(std::lround(scale * 100.0)), int32_t{100});
    }

    /// Covers the battlefield.
    ///
    /// @param seen what the screen is placed on
    /// @return the battlefield; empty off a match
    [[nodiscard]] LayerPlacement placement(const LayerView& seen) const override {
        const kit::Point points = battlefield_points(seen);
        if (points.x <= 0 || points.y <= 0 || seen.match_layout == nullptr)
            return {};
        const oa::ui::display_layout::MatchLayout& layout = *seen.match_layout;
        return {
            {layout.battlefield_x(),
             layout.battlefield_y(),
             layout.battlefield_width(),
             layout.battlefield_height()},
            points.x,
            points.y,
            scale_percent(layout)
        };
    }

    /// Lays the panels out across the battlefield.
    ///
    /// @param seen what the screen is placed on
    void lay_out(const LayerView& seen) override {
        const kit::Point points = battlefield_points(seen);
        if (points.x <= 0 || points.y <= 0)
            return;
        const std::size_t seats = runtime_.brain_lab_state().setup.seats.size();
        if (points.x == layout_.size.x && points.y == layout_.size.y && seats == layout_.seats &&
            inspecting() == laid_inspecting_ && editing() == laid_editing_)
            return;
        lay_out_at(points);
    }

    /// The match under the panels still takes input.
    ///
    /// @return false
    [[nodiscard]] bool modal() const override { return false; }

    /// The battlefield is not darkened.
    ///
    /// @return false
    [[nodiscard]] bool backdrop() const override { return false; }

    /// The panels are laid over the battlefield by their opacity.
    ///
    /// @return false
    [[nodiscard]] bool opaque() const override { return false; }

    /// Tells whether a point lies on a panel while they show.
    ///
    /// @param at the point, in the screen's points
    /// @return true on the seat bar or the dock
    [[nodiscard]] bool covers_point(kit::Point at) const override {
        return shown() && panels::covers(layout_, at);
    }

    /// The panels change only when their revision does.
    ///
    /// @return true
    [[nodiscard]] bool revision_covers_drawing() const override { return true; }

    /// Draws the panels while they show.
    ///
    /// @param canvas the battlefield's picture
    void draw(const kit::Canvas& canvas) const override {
        if (!shown())
            return;
        panels::draw(canvas, layout_, view(), words_);
    }

    /// Takes the pointer on the panels; off them it goes on to the match.
    /// A press acts at once.
    ///
    /// @param kind the pointer event
    /// @param button the button, 1 for the left
    /// @param at the pointer, in the screen's points
    /// @param finger_reach unused; a finger uses the same rectangles
    /// @return what the panels did
    LayerAnswer pointer(
        ScreenInputKind kind, uint8_t button, kit::Point at, int32_t /*finger_reach*/
    ) override {
        if (!shown())
            return LayerAnswer::pass;
        const bool on_panel = panels::covers(layout_, at);
        const kit::ControlId under = on_panel ? kit::hit(layout_.list, at) : kit::no_control;
        if (kind == ScreenInputKind::pointer_move) {
            if (under != hovered_) {
                hovered_ = under;
                ++revision_;
                return on_panel ? LayerAnswer::redraw : LayerAnswer::pass;
            }
            return on_panel ? LayerAnswer::none : LayerAnswer::pass;
        }
        if (!on_panel) {
            // A press on the match hands the keys back to it.
            BrainLabState& state = runtime_.brain_lab_state();
            if (kind == ScreenInputKind::pointer_down &&
                (state.run_to_focused || state.editor.focused || state.editor.find_focused)) {
                state.run_to_focused = false;
                state.editor.focused = false;
                state.editor.find_focused = false;
                ++revision_;
            }
            return LayerAnswer::pass;
        }
        if (kind != ScreenInputKind::pointer_down || button != SDL_BUTTON_LEFT)
            return LayerAnswer::none;
        press(under, at);
        ++revision_;
        return LayerAnswer::redraw;
    }

    /// Takes a key while the run-to field is focused; every other key goes
    /// on to the match. The editor takes its keys in shortcut.
    ///
    /// @param pressed the key
    /// @return what the panels did
    LayerAnswer key(kit::Key pressed, uint32_t /*sdl_key*/) override {
        BrainLabState& state = runtime_.brain_lab_state();
        // The editor took its keys in shortcut; what it passed goes on.
        if (!shown() || !state.run_to_focused)
            return LayerAnswer::pass;
        if (pressed == kit::Key::escape) {
            state.run_to_focused = false;
        } else if (pressed == kit::Key::enter) {
            run();
        } else if (pressed == kit::Key::backspace) {
            if (!state.run_to_text.empty())
                state.run_to_text.pop_back();
        } else {
            return LayerAnswer::none;
        }
        ++revision_;
        return LayerAnswer::redraw;
    }

    /// While the editor's lines or its find field take the keys, hands them
    /// the keys (brain_lab_editor_key). While the run-to field is focused,
    /// keeps every key from the match: Enter runs, Escape leaves the field,
    /// Backspace takes a digit back, and the digits arrive as text.
    ///
    /// @param sdl_key the key
    /// @return what the panels did
    LayerAnswer shortcut(uint32_t sdl_key, uint16_t modifiers) override {
        const BrainLabState& state = runtime_.brain_lab_state();
        if (shown() && (state.editor.focused || state.editor.find_focused))
            return runtime_.brain_lab_editor_key(sdl_key, modifiers) ? LayerAnswer::redraw
                                                                     : LayerAnswer::pass;
        if (!shown() || !state.run_to_focused)
            return LayerAnswer::pass;
        if (sdl_key == SDLK_RETURN || sdl_key == SDLK_KP_ENTER)
            return key(kit::Key::enter, sdl_key);
        if (sdl_key == SDLK_ESCAPE)
            return key(kit::Key::escape, sdl_key);
        if (sdl_key == SDLK_BACKSPACE)
            return key(kit::Key::backspace, sdl_key);
        return LayerAnswer::none;
    }

    /// Takes text typed into the editor's lines or its find field, and
    /// digits typed into the focused run-to field.
    ///
    /// @param utf8 the typed text
    /// @return what the panels did
    LayerAnswer text(std::string_view utf8) override {
        BrainLabState& state = runtime_.brain_lab_state();
        if (shown() && (state.editor.focused || state.editor.find_focused))
            return runtime_.brain_lab_editor_text(utf8) ? LayerAnswer::redraw : LayerAnswer::pass;
        if (!shown() || !state.run_to_focused)
            return LayerAnswer::pass;
        for (const char typed : utf8)
            if (typed >= '0' && typed <= '9' && state.run_to_text.size() < kRunDigits)
                state.run_to_text.push_back(typed);
        ++revision_;
        return LayerAnswer::redraw;
    }

    /// Returns the field that takes typed text: the editor's lines, its
    /// find field, or the run-to field.
    ///
    /// @return the field; none while none takes the keys
    [[nodiscard]] std::optional<kit::Rect> text_field() const override {
        if (!shown())
            return std::nullopt;
        const BrainLabState& state = runtime_.brain_lab_state();
        if (state.editor.focused && layout_.editor_text.width > 0)
            return layout_.editor_text;
        if (state.editor.find_focused && layout_.editor_find.width > 0)
            return layout_.editor_find;
        if (!state.run_to_focused)
            return std::nullopt;
        return layout_.run_to;
    }

    /// Scrolls the editor's lines or files, the console or the unit
    /// inspector under the pointer; elsewhere the wheel goes on.
    ///
    /// @param at the pointer, in the screen's points
    /// @param notches the turn; positive away from the player, back in time
    ///     in the console and up in the inspector
    /// @return what the panels did
    LayerAnswer wheel(kit::Point at, float notches) override {
        if (shown() &&
            (kit::contains(layout_.editor_text, at) || kit::contains(layout_.editor_numbers, at) ||
             kit::contains(layout_.editor_files, at))) {
            const int32_t rows = static_cast<int32_t>(std::lround(notches * kWheelLines));
            if (rows == 0)
                return LayerAnswer::none;
            scroll_editor(rows, kit::contains(layout_.editor_files, at));
            ++revision_;
            return LayerAnswer::redraw;
        }
        if (shown() && kit::contains(layout_.inspector_rows, at)) {
            const int32_t rows = static_cast<int32_t>(std::lround(notches * kWheelLines));
            if (rows == 0)
                return LayerAnswer::none;
            scroll_inspector(rows);
            ++revision_;
            return LayerAnswer::redraw;
        }
        if (!shown() || !kit::contains(layout_.lines, at))
            return shown() && panels::covers(layout_, at) ? LayerAnswer::none : LayerAnswer::pass;
        const int32_t lines = static_cast<int32_t>(std::lround(notches * kWheelLines));
        if (lines == 0)
            return LayerAnswer::none;
        scroll(lines);
        ++revision_;
        return LayerAnswer::redraw;
    }

    /// Returns the controls while the panels show, for automation.
    ///
    /// @return the display list
    [[nodiscard]] kit::DisplayList display_list() const override {
        if (!shown())
            return {};
        kit::DisplayList list = layout_.list;
        const BrainLabState& state = runtime_.brain_lab_state();
        // A filter's and a row's state, for automation.
        for (kit::Control& control : list.controls) {
            if (control.id >= panels::kind_filter &&
                control.id < panels::kind_filter + static_cast<int32_t>(brain_lab_line_kinds))
                control.checked =
                    (state.console_kinds & (1U << (control.id - panels::kind_filter))) != 0;
            else if (
                control.id >= panels::seat_filter &&
                control.id < panels::seat_filter + static_cast<int32_t>(brain_lab_stream_seats)
            )
                control.checked =
                    (state.console_seats & (1U << (control.id - panels::seat_filter))) != 0;
            else if (
                control.id >= panels::seat_row &&
                control.id < panels::seat_row + static_cast<int32_t>(brain_lab_stream_seats)
            )
                control.checked = runtime_.brain_lab_viewed() == control.id - panels::seat_row;
            else if (control.id == panels::whole_map)
                control.checked = runtime_.brain_lab_viewed() < 0;
            else if (control.id == panels::run_to_field)
                control.text = state.run_to_text;
            else if (control.id == panels::inspector_area)
                control.text = std::to_string(state.inspected);
            else if (control.id == panels::editor_find)
                control.text = state.editor.find;
            else if (control.id == panels::editor_text) {
                // The file shown and the caret's line, as path:line.
                const BrainLabBuffer* buffer = brain_lab_current(state.editor);
                control.text = buffer == nullptr ? std::string()
                                                 : buffer->path + ":" +
                                                       std::to_string(buffer->area.caret.line + 1);
            } else if (control.id == panels::editor_button)
                control.checked = state.editor.shown;
            else if (control.id == panels::reload_button)
                control.enabled = state.reload_offered != 0;
        }
        return list;
    }

    /// Returns the pointer's hover.
    ///
    /// @return the interaction
    [[nodiscard]] kit::Interaction interaction() const override {
        kit::Interaction interaction;
        interaction.hovered = hovered_;
        const BrainLabState& state = runtime_.brain_lab_state();
        if (state.run_to_focused)
            interaction.focused = panels::run_to_field;
        else if (state.editor.focused)
            interaction.focused = panels::editor_text;
        else if (state.editor.find_focused)
            interaction.focused = panels::editor_find;
        return interaction;
    }

    /// Closes once the Brain Lab match has ended; redraws when the streams
    /// or the clock moved.
    ///
    /// @return close, redraw or none
    LayerAnswer tick() override {
        if (!runtime_.brain_lab_running())
            return LayerAnswer::close;
        // The inspector and the editor opening or closing take their room,
        // or give it back.
        if ((inspecting() != laid_inspecting_ || editing() != laid_editing_) && layout_.size.x > 0)
            lay_out_at(layout_.size);
        const BrainLabState& state = runtime_.brain_lab_state();
        const Seen seen{
            state.streams.revision(),
            shown(),
            runtime_.brain_lab_paused(),
            state.run_to.has_value(),
            runtime_.brain_lab_viewed(),
            state.inspection_revision,
            state.inspector_skip,
            state.editor.revision,
            state.reload_offered,
            state.reloads_made,
            state.replaying
        };
        if (seen == seen_)
            return LayerAnswer::none;
        seen_ = seen;
        ++revision_;
        return LayerAnswer::redraw;
    }

    /// Returns a number that changes whenever what the panels draw does.
    ///
    /// @return the revision
    [[nodiscard]] uint64_t revision() const override { return revision_; }

    /// The panels keep nothing of their own once they close.
    void close(bool /*by_key*/) override {}

  private:

    /// Tells whether a unit is inspected, so the inspector takes its column.
    ///
    /// @return true while one is
    [[nodiscard]] bool inspecting() const { return runtime_.brain_lab_inspected() != 0; }

    /// Tells whether the editor is open, so it takes its room.
    ///
    /// @return true while it is
    [[nodiscard]] bool editing() const { return runtime_.brain_lab_editor_shown(); }

    /// Lays the panels out across a battlefield of a size, with the
    /// inspector's column while a unit is inspected.
    ///
    /// @param points the battlefield, in the panels' points
    void lay_out_at(kit::Point points) {
        laid_inspecting_ = inspecting();
        laid_editing_ = editing();
        BrainLabState& state = runtime_.brain_lab_state();
        layout_ = panels::lay_out(
            points,
            state.setup.seats.size(),
            words_,
            runtime_.oa_layer().screen_fonts(),
            laid_inspecting_,
            laid_editing_
        );
        // The page keys and the scroll keep to the lines that show.
        state.editor.rows = layout_.editor_rows;
        if (BrainLabBuffer* buffer = brain_lab_current(state.editor))
            kit::area_show(buffer->area, state.editor.rows);
        ++revision_;
    }

    /// Tells whether the panels show.
    ///
    /// @return true while a Brain Lab match runs and the panels are not hidden
    [[nodiscard]] bool shown() const {
        // The game menu and photo mode have the battlefield to themselves.
        return runtime_.brain_lab_running() && runtime_.brain_lab_state().panels_shown &&
               !runtime_.match_paused_ && !runtime_.photo_mode() && layout_.seat_bar.width > 0;
    }

    /// Returns what the panels show this frame.
    ///
    /// @return the view
    [[nodiscard]] panels::View view() const {
        const BrainLabState& state = runtime_.brain_lab_state();
        panels::View shown_view;
        shown_view.streams = &state.streams;
        shown_view.seats = seat_views();
        shown_view.viewed = runtime_.brain_lab_viewed();
        shown_view.console_seats = state.console_seats;
        shown_view.console_kinds = state.console_kinds;
        shown_view.console_skip =
            state.console_anchor == 0
                ? 0
                : state.streams.newer_than(
                      state.console_seats, state.console_kinds, state.console_anchor
                  );
        shown_view.paused = runtime_.brain_lab_paused();
        const uint32_t tick = runtime_.match_ != nullptr ? runtime_.match_->state().game.tick : 0;
        std::string clock = with_tick(lab_word(kTickLine), tick);
        if (state.run_to)
            clock +=
                " · " +
                with_tick(lab_word(state.replaying ? kReplayingTo : kRunningTo), *state.run_to);
        else if (shown_view.paused)
            clock += " · " + lab_word(kPaused);
        // From the first reload on, the match no longer repeats from its setup.
        if (state.reloads_made > 0 && !state.reloads.empty())
            clock += " · " + with_tick(lab_word(kChanged), state.reloads.front().reload.tick);
        if (!state.run_refusal.empty())
            clock += " · " + state.run_refusal;
        shown_view.clock = std::move(clock);
        shown_view.run_to = state.run_to_text;
        shown_view.run_to_focused = state.run_to_focused;
        shown_view.hovered = hovered_;
        if (state.inspected != 0)
            shown_view.unit = &state.inspection;
        shown_view.inspector_skip = state.inspector_skip;
        shown_view.editor = &state.editor;
        shown_view.reload_offered = state.reload_offered != 0;
        return shown_view;
    }

    /// Acts on a press of a control.
    ///
    /// @param control the control pressed; no_control does nothing
    /// @param at where it was pressed, in the screen's points
    void press(kit::ControlId control, kit::Point at) {
        BrainLabState& state = runtime_.brain_lab_state();
        BrainLabEditor& editor = state.editor;
        if (control != panels::run_to_field)
            state.run_to_focused = false;
        // A press in the editor's lines or its find field gives it the keys;
        // its buttons leave them where they were; a press elsewhere takes them.
        const bool editor_button = control == panels::editor_save ||
                                   control == panels::editor_previous ||
                                   control == panels::editor_next;
        if (!editor_button) {
            editor.focused = control == panels::editor_text;
            editor.find_focused = control == panels::editor_find;
            ++editor.revision;
        }
        const auto every = static_cast<BrainLabSeats>((1U << layout_.seats) - 1U);
        if (control == panels::editor_button) {
            if (editor.shown)
                runtime_.close_brain_lab_editor();
            else
                std::ignore = runtime_.open_brain_lab_editor(-1);
        } else if (control == panels::reload_button) {
            std::ignore = runtime_.ask_brain_lab_reload();
        } else if (control == panels::editor_close) {
            runtime_.close_brain_lab_editor();
        } else if (control == panels::editor_save) {
            std::ignore = runtime_.save_brain_lab_editor();
        } else if (control == panels::editor_previous || control == panels::editor_next) {
            std::ignore = brain_lab_find(editor, control == panels::editor_next);
            if (BrainLabBuffer* buffer = brain_lab_current(editor))
                kit::area_show(buffer->area, editor.rows);
        } else if (control == panels::editor_files) {
            if (const std::optional<std::size_t> file = panels::editor_file_at(layout_, editor, at))
                std::ignore = runtime_.open_brain_lab_file(editor.files[*file], 0);
        } else if (control == panels::timeline_area) {
            // A mark or a column of the timeline runs the match to its tick,
            // playing it again from its start for a tick already passed.
            if (const std::optional<uint32_t> tick = panels::timeline_tick_at(layout_, view(), at))
                std::ignore = runtime_.run_brain_lab_to(*tick);
        } else if (control == panels::console_area) {
            // A line that names a brain's source opens the editor there.
            if (const BrainLabLine* line = panels::console_line_at(layout_, view(), at))
                if (const std::optional<BrainLabSource> source = brain_lab_source_of(line->text))
                    std::ignore =
                        runtime_.open_brain_lab_source(line->seat, source->path, source->line);
        } else if (control == panels::editor_text) {
            if (const std::optional<kit::AreaPlace> place =
                    panels::editor_place(layout_, editor, at, runtime_.oa_layer().screen_fonts()))
                if (BrainLabBuffer* buffer = brain_lab_current(editor))
                    kit::area_place(buffer->area, *place);
        } else if (control == panels::whole_map) {
            runtime_.show_brain_lab_view(-1);
        } else if (control == panels::inspector_close) {
            runtime_.inspect_brain_lab_unit(0);
        } else if (control == panels::pause_button) {
            runtime_.set_brain_lab_paused(!runtime_.brain_lab_paused());
        } else if (control == panels::step_button) {
            std::ignore = runtime_.step_brain_lab();
        } else if (control == panels::run_to_field) {
            state.run_to_focused = true;
        } else if (control == panels::run_button) {
            run();
        } else if (control == panels::all_seats_filter) {
            state.console_seats = every;
            state.console_anchor = 0;
        } else if (
            control >= panels::kind_filter &&
            control < panels::kind_filter + static_cast<int32_t>(brain_lab_line_kinds)
        ) {
            state.console_kinds ^=
                static_cast<BrainLabKinds>(1U << (control - panels::kind_filter));
            state.console_anchor = 0;
        } else if (
            control >= panels::seat_filter &&
            control < panels::seat_filter + static_cast<int32_t>(layout_.seats)
        ) {
            state.console_seats ^=
                static_cast<BrainLabSeats>(1U << (control - panels::seat_filter));
            state.console_anchor = 0;
        } else if (
            control >= panels::seat_row &&
            control < panels::seat_row + static_cast<int32_t>(layout_.seats)
        ) {
            runtime_.show_brain_lab_view(control - panels::seat_row);
        }
    }

    /// Runs to the tick in the run-to field.
    void run() {
        BrainLabState& state = runtime_.brain_lab_state();
        uint32_t tick = 0;
        if (!read_tick(state.run_to_text, tick))
            return;
        state.run_to_focused = false;
        std::ignore = runtime_.run_brain_lab_to(tick);
    }

    /// Scrolls the console: back in time for a positive count, forward for
    /// a negative one. Scrolled forward past the newest line, it follows
    /// the newest again.
    ///
    /// @param lines how many lines
    void scroll(int32_t lines) {
        BrainLabState& state = runtime_.brain_lab_state();
        const BrainLabStreams& streams = state.streams;
        const std::size_t matching = streams.count(state.console_seats, state.console_kinds);
        const std::size_t rows = layout_.line_rows;
        if (matching <= rows) {
            state.console_anchor = 0;
            return;
        }
        const std::size_t skip =
            state.console_anchor == 0
                ? 0
                : streams.newer_than(
                      state.console_seats, state.console_kinds, state.console_anchor
                  );
        const int64_t wanted = static_cast<int64_t>(skip) + lines;
        const auto most = static_cast<int64_t>(matching - rows);
        const int64_t kept = std::clamp<int64_t>(wanted, 0, most);
        if (kept == 0) {
            state.console_anchor = 0;
            return;
        }
        const std::vector<const BrainLabLine*> bottom = streams.lines(
            state.console_seats, state.console_kinds, static_cast<std::size_t>(kept), 1
        );
        state.console_anchor = bottom.empty() ? 0 : bottom.front()->number;
    }

    /// Scrolls the inspector's rows: up toward the top for a positive
    /// count, down for a negative one, no further than its last row.
    ///
    /// @param rows how many rows
    void scroll_inspector(int32_t rows) {
        BrainLabState& state = runtime_.brain_lab_state();
        const std::size_t total = panels::inspector_rows(view(), words_).size();
        const auto most = static_cast<int64_t>(
            total > layout_.inspector_row_count ? total - layout_.inspector_row_count : 0
        );
        state.inspector_skip = static_cast<std::size_t>(
            std::clamp<int64_t>(static_cast<int64_t>(state.inspector_skip) - rows, 0, most)
        );
    }

    /// Scrolls the editor's lines or its file list: up toward the top for a
    /// positive count, down for a negative one, no further than the last.
    ///
    /// @param rows how many rows
    /// @param files true for the file list
    void scroll_editor(int32_t rows, bool files) {
        BrainLabEditor& editor = runtime_.brain_lab_state().editor;
        if (files) {
            const std::size_t total = editor.files.size();
            const auto most = static_cast<int64_t>(
                total > layout_.editor_file_rows ? total - layout_.editor_file_rows : 0
            );
            editor.files_skip = static_cast<std::size_t>(
                std::clamp<int64_t>(static_cast<int64_t>(editor.files_skip) - rows, 0, most)
            );
        } else if (BrainLabBuffer* buffer = brain_lab_current(editor)) {
            const std::size_t total = buffer->area.lines.size();
            const auto most =
                static_cast<int64_t>(total > layout_.editor_rows ? total - layout_.editor_rows : 0);
            buffer->area.top = static_cast<std::size_t>(
                std::clamp<int64_t>(static_cast<int64_t>(buffer->area.top) - rows, 0, most)
            );
        }
        ++editor.revision;
    }

    /// Returns each seat as the panels show it: its number and player, and
    /// its colour.
    ///
    /// @return the seats, in player order
    [[nodiscard]] std::vector<panels::SeatView> seat_views() const {
        std::vector<panels::SeatView> views;
        if (!runtime_.brain_lab_running())
            return views;
        const oa::World& world = runtime_.match_->state();
        const BrainLabSetup& setup = runtime_.brain_lab_state().setup;
        for (std::size_t seat = 0; seat < setup.seats.size() && seat < OA_PLAYER_COUNT; ++seat) {
            panels::SeatView shown_seat;
            const BrainLabSeat& chosen = setup.seats[seat];
            shown_seat.brain = !brain_lab_seat_builtin(chosen.brain);
            std::string who;
            if (shown_seat.brain) {
                const std::string_view named = runtime_.brain_logs_[seat].name();
                who = named.empty() ? runtime_.brain_seat_id_[seat] : std::string(named);
            } else {
                who = lab_word(kBuiltIn) + " · " + level_word(chosen.level);
            }
            shown_seat.name = std::to_string(seat + 1) + " " + who;
            const std::size_t entry =
                std::size_t{oa::ui::hud::player_dot_color(world, static_cast<uint8_t>(seat))} *
                kPaletteStride;
            const auto& palette = runtime_.match_palette_;
            if (entry + 2 < palette.size())
                shown_seat.colour = {palette[entry], palette[entry + 1], palette[entry + 2]};
            views.push_back(std::move(shown_seat));
        }
        return views;
    }

    Runtime& runtime_;                        ///< the runtime
    panels::Words words_{};                   ///< the words, in the language shown when they opened
    panels::Layout layout_{};                 ///< where everything is
    kit::ControlId hovered_{kit::no_control}; ///< the control under the pointer
    uint64_t revision_{1};                    ///< changes with what is drawn
    bool laid_inspecting_{};                  ///< the layout has the inspector's column
    bool laid_editing_{};                     ///< the layout has the editor

    /// What the panels draw from, as the last tick saw it.
    struct Seen {
        uint64_t streams{};             ///< the streams' revision
        bool shown{};                   ///< the panels show
        bool paused{};                  ///< the match is paused
        bool running_to{};              ///< a run to a tick is on
        int32_t viewed{-1};             ///< the seat whose view shows
        uint64_t inspection{};          ///< the inspector's revision
        std::size_t inspector_skip{};   ///< the inspector's rows scrolled out
        uint64_t editor{};              ///< the editor's revision
        BrainLabSeats reload_offered{}; ///< the seats offered a reload
        std::size_t reloads{};          ///< the reloads the match has made
        bool replaying{};               ///< the match replays the one before it
        /// Tells whether two are the same.
        ///
        /// @return true when every field is
        bool operator==(const Seen&) const = default;
    };

    Seen seen_{}; ///< what the last tick saw
};

int32_t Runtime::brain_lab_viewed() const noexcept {
    if (!brain_lab_running() || watched_player_ >= OA_PLAYER_COUNT)
        return -1;
    return static_cast<int32_t>(watched_player_);
}

bool Runtime::brain_lab_collecting() const noexcept {
    return brain_lab_ != nullptr && brain_lab_->collecting;
}

void Runtime::brain_lab_take_log(std::string_view text) noexcept {
    if (!brain_lab_collecting())
        return;
    try {
        brain_lab_->streams.take_log(text);
    } catch (const std::exception&) {
        // A line kept for the console must not escape into the tick.
    }
}

void Runtime::brain_lab_take_print(uint8_t player, uint32_t tick, std::string_view line) noexcept {
    if (!brain_lab_collecting())
        return;
    try {
        brain_lab_->streams.take_print(player, tick, line);
    } catch (const std::exception&) {
        // A printed line must not escape into the tick.
    }
}

void Runtime::brain_lab_take_stop(
    uint8_t player, uint32_t tick, const oa::data::script_host::ScriptError& error
) noexcept {
    if (!brain_lab_collecting())
        return;
    try {
        std::string described = oa::data::script_host::describe(error);
        if (described.empty())
            described = error.message;
        brain_lab_->streams.take_stop(player, tick, described, error.traceback);
    } catch (const std::exception&) {
        // The stop must not escape into the tick.
    }
}

void Runtime::sample_brain_lab_tick() {
    if (!brain_lab_collecting() || match_ == nullptr)
        return;
    BrainLabState& state = *brain_lab_;
    const std::size_t seats = std::min(state.setup.seats.size(), std::size_t{OA_PLAYER_COUNT});
    const oa::World& world = match_->state();
    std::array<uint32_t, OA_PLAYER_COUNT> units{};
    std::array<int64_t, OA_PLAYER_COUNT> army{};
    for (const auto& slot : match_->world().slots) {
        if (slot.unit == nullptr || slot.record.type_index == 0)
            continue;
        const uint8_t owner = slot.record.owner_index;
        if (owner >= seats)
            continue;
        ++units[owner];
        // A finished unit that moves counts toward the army, at its metal cost.
        if (slot.build_remaining != 0.0F || world.unit_defs == nullptr ||
            slot.record.type_index >= world.unit_def_count)
            continue;
        const oa::UnitDef& type = world.unit_defs[slot.record.type_index];
        if (type.max_velocity > 0)
            army[owner] += brain_match_whole(static_cast<double>(type.build_cost_metal));
    }
    for (std::size_t seat = 0; seat < seats; ++seat) {
        const auto player = static_cast<uint8_t>(seat);
        const oa::Player& record = world.game.players[seat];
        BrainLabSample sample;
        sample.tick = world.game.tick;
        sample.metal = brain_match_whole(static_cast<double>(record.metal));
        sample.energy = brain_match_whole(static_cast<double>(record.energy));
        sample.units = units[seat];
        sample.army = army[seat];
        sample.brain = !brain_lab_seat_builtin(state.setup.seats[seat].brain);
        if (sample.brain) {
            const uint64_t total = oa::sim::brains::seat_instructions(*match_, player);
            sample.instructions =
                total >= state.instructions_seen[seat] ? total - state.instructions_seen[seat] : 0;
            state.instructions_seen[seat] = total;
            sample.budget = oa::data::script_host::default_tick_allowance;
            note_brain_lab_refusals(player, sample.tick);
            if (const oa::data::script_host::Sandbox* sandbox =
                    oa::sim::brains::seat_sandbox(*match_, player)) {
                sample.sandbox = true;
                sample.bank = sandbox->bank_balance();
                sample.bank_limit = sandbox->bank_limit();
                sample.memory = sandbox->memory_in_use();
            }
        }
        state.streams.take_sample(player, sample);
    }
    // A unit's order lines go once its slot is empty, so a unit that takes
    // the slot later starts with none.
    for (const uint16_t unit : state.streams.ordered_units())
        if (world.units == nullptr || unit >= world.unit_slot_count ||
            world.units[unit].type_index == 0)
            state.streams.forget_unit(unit);
    read_brain_lab_unit();
}

void Runtime::note_brain_lab_refusals(uint8_t player, uint32_t tick) {
    BrainLabState& state = *brain_lab_;
    const oa::sim::brains::SeatOrders orders = oa::sim::brains::seat_orders(*match_, player);
    const std::array<uint64_t, 6> now{
        orders.not_own,
        orders.dead,
        orders.not_seen,
        orders.not_buildable,
        orders.over_limit,
        orders.by_engine
    };
    static constexpr std::array<std::string_view, 6> words{
        "not-own", "dead", "not-seen", "not-buildable", "over-limit", "by-engine"
    };
    std::array<uint64_t, 6>& seen = state.refusals_seen[player];
    std::string reasons;
    uint64_t count = 0;
    for (std::size_t reason = 0; reason < now.size(); ++reason) {
        // A seat handed back reads no counts; nothing more is refused then.
        const uint64_t more = now[reason] > seen[reason] ? now[reason] - seen[reason] : 0;
        if (now[reason] > seen[reason])
            seen[reason] = now[reason];
        if (more == 0)
            continue;
        if (!reasons.empty())
            reasons += ' ';
        reasons += std::string(words[reason]) + " " + std::to_string(more);
        count += more;
    }
    if (count > 0)
        state.streams.take_refusals(
            player, tick, static_cast<uint32_t>(std::min<uint64_t>(count, UINT32_MAX)), reasons
        );
}

void Runtime::open_brain_lab_panels() {
    if (options_.headless_check || !brain_lab_running())
        return;
    if (oa_layer().find(brain_lab_panels::screen_name) != nullptr)
        return;
    if (oa_layer().screen_fonts() == nullptr)
        return;
    oa_layer().push(std::make_unique<BrainLabPanelsScreen>(*this));
}

bool Runtime::brain_lab_paused() const noexcept {
    return brain_lab_running() &&
           (match_->state().game.sim_run_flags & oa::ui::console::kSimRunPaused) != 0;
}

void Runtime::set_brain_lab_paused(bool paused) {
    if (!brain_lab_running())
        return;
    brain_lab_->run_to.reset();
    brain_lab_->run_refusal.clear();
    if (paused == brain_lab_paused() || match_finished_)
        return;
    // The game's own pause: the bit the clock holds the match by.
    run_console_hotkey(oa::ui::console::hotkey::pause);
    snap_held_clock();
}

bool Runtime::step_brain_lab() {
    // The game menu holds the match, as it does a skirmish.
    if (!brain_lab_running() || match_finished_ || match_tick_blocked_ || match_paused_)
        return false;
    set_brain_lab_paused(true);
    if (!brain_lab_paused())
        return false;
    const uint32_t before = match_->state().game.tick;
    oa::base::float_precision::restore_program_float_control();
    match_timing_.pending_steps = 1;
    try {
        std::ignore = run_one_match_step();
    } catch (const std::exception& error) {
        report_match_tick_error(error.what());
    }
    finish_match_steps();
    snap_held_clock();
    return match_->state().game.tick != before;
}

std::string Runtime::run_brain_lab_to(uint32_t tick) {
    if (!brain_lab_running())
        return "no Brain Lab match runs";
    BrainLabState& state = *brain_lab_;
    const uint32_t now = match_->state().game.tick;
    state.run_refusal.clear();
    // A tick already passed is reached by playing the match again from its
    // start, from the next frame: the press that asks for it is on panels
    // that go with the match. The tick on screen is where the match is.
    if (tick < now) {
        state.replay_due = tick;
        return {};
    }
    if (tick == now)
        return {};
    set_brain_lab_paused(true);
    state.run_to = tick;
    return {};
}

void Runtime::advance_brain_lab_run() {
    if (!brain_lab_running() || !brain_lab_->run_to)
        return;
    BrainLabState& state = *brain_lab_;
    const uint32_t target = *state.run_to;
    // The person's pause taken back, or the match over, ends the run.
    if (!brain_lab_paused() || match_finished_ || match_tick_blocked_ ||
        match_->outcome() != oa::sim::scenario::Outcome::ongoing) {
        state.run_to.reset();
        state.replaying = false;
        return;
    }
    // The game menu holds the run where it is.
    if (match_paused_)
        return;
    const auto started = std::chrono::steady_clock::now();
    oa::base::float_precision::restore_program_float_control();
    uint32_t ran = 0;
    try {
        while (match_->state().game.tick < target && ran < kRunTicksAFrame &&
               match_->outcome() == oa::sim::scenario::Outcome::ongoing) {
            if (!run_one_match_step())
                break;
            ++ran;
            if (std::chrono::steady_clock::now() - started >= kRunTimeAFrame)
                break;
        }
    } catch (const std::exception& error) {
        report_match_tick_error(error.what());
    }
    match_timing_.pending_steps = static_cast<int32_t>(ran);
    finish_match_steps();
    snap_held_clock();
    if (match_->state().game.tick >= target || ran == 0) {
        state.run_to.reset();
        state.replaying = false;
    }
}

void Runtime::show_brain_lab_view(int32_t seat) {
    if (!brain_lab_running())
        return;
    const auto seats = static_cast<int32_t>(brain_lab_->setup.seats.size());
    if (seat < 0 || seat >= seats) {
        switch_watched_view(oa::ui::hud::ViewSwitch::own_view);
        return;
    }
    resource_panel_.viewed_slot = static_cast<uint8_t>(seat);
    switch_watched_view(oa::ui::hud::ViewSwitch::view_player);
}

bool Runtime::brain_lab_action(std::string_view id) {
    if (!brain_lab_running())
        return false;
    BrainLabState& state = *brain_lab_;
    if (id == "watch.lab-pause") {
        set_brain_lab_paused(!brain_lab_paused());
        return true;
    }
    if (id == "watch.lab-step") {
        std::ignore = step_brain_lab();
        return true;
    }
    if (id == "watch.lab-run-to") {
        // The field takes the digits; Enter runs.
        state.panels_shown = true;
        state.run_to_focused = true;
        return true;
    }
    if (id == "watch.lab-panels") {
        state.panels_shown = !state.panels_shown;
        if (!state.panels_shown)
            state.run_to_focused = false;
        return true;
    }
    if (id == "watch.lab-whole-map") {
        show_brain_lab_view(-1);
        return true;
    }
    if (id == "watch.lab-drawing") {
        show_brain_lab_drawing(!state.drawing_shown);
        return true;
    }
    if (id == "watch.lab-reload") {
        std::ignore = ask_brain_lab_reload();
        return true;
    }
    if (id == "watch.lab-editor") {
        if (state.editor.shown)
            close_brain_lab_editor();
        else
            std::ignore = open_brain_lab_editor(-1);
        return true;
    }
    if (id != "watch.lab-next-seat" && id != "watch.lab-previous-seat")
        return false;
    // The views go round: the whole map, then each seat in order.
    const auto views = static_cast<int32_t>(state.setup.seats.size()) + 1;
    const int32_t view = brain_lab_viewed() + 1;
    const int32_t next =
        id == "watch.lab-next-seat" ? (view + 1) % views : (view + views - 1) % views;
    show_brain_lab_view(next - 1);
    return true;
}

} // namespace oa::app
