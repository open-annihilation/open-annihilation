// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Brain Lab panels over a windowed match: the seat bar, the clock, the
// console and the timeline (brain_lab/panels.hpp), a screen of the OA layer
// named brain-lab-panels laid over the battlefield. The panels are not
// modal: a press off them goes on to the match. Each seat's prints, stops
// and brain log reach the match's streams through the brain hooks, and each
// tick's end samples every seat. The clock pauses, steps one tick and runs
// to a tick through the match's own steps. A click on a unit shows it in
// the unit inspector, which each tick's end reads again
// (desk.cpp). The editor shows a brain's files and
// takes the keys while its lines do (editor.cpp), and
// Reload brain reloads a brain whose files changed between two ticks
// (reload.cpp). Each panel collapses to its title bar;
// the dock's grip and split, the inspector's title bar and its corner are
// dragged, and how the panels were left is kept in the preferences. Nothing
// here writes the match but its pause and those steps.

#include "oa/app/brain_lab_desk.hpp"

#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab/editor.hpp"
#include "oa/app/brain_lab/panels.hpp"
#include "oa/app/brain_lab/streams.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/text_area.hpp"
#include "oa/ui/oa_layer.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

using oa::ui::oa_layer::LayerAnswer;
using oa::ui::oa_layer::LayerPlacement;
using oa::ui::oa_layer::LayerScreen;
using oa::ui::oa_layer::LayerView;
namespace kit = oa::ui::kit;
namespace panels = oa::app::brain_lab_panels;

/// The console lines one notch of the wheel scrolls.
constexpr int32_t kWheelLines = 3;
/// The most digits the run-to field takes.
constexpr std::size_t kRunDigits = 9;
/// How far a press on a handle must move before it drags, in points.
constexpr int32_t kDragSlop = 2;

// The words the panels show, in English; each passes through lab_word.

constexpr std::string_view kWholeMap = "Whole map";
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
constexpr std::string_view kDraws = "Random draws";
constexpr std::string_view kStops = "Stops";
constexpr std::string_view kDebug = "Debug";
constexpr std::string_view kAllSeats = "All seats";
constexpr std::string_view kPause = "Pause";
constexpr std::string_view kResume = "Resume";
constexpr std::string_view kStep = "Step";
constexpr std::string_view kRunToTick = "Run to tick";
/// The run-to field's button: Brain Lab's own word, as "Run" is the photo panel's Resume.
constexpr std::string_view kRun = "Go";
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
constexpr std::string_view kMore = "More orders not shown";
constexpr std::string_view kEditor = "Editor";
constexpr std::string_view kSave = "Save";
constexpr std::string_view kFind = "Find";
constexpr std::string_view kPrevious = "Previous";
constexpr std::string_view kNext = "Next";
constexpr std::string_view kNoFile = "No file is open.";
constexpr std::string_view kReloadBrain = "Reload brain";
constexpr std::string_view kChanged = "Changed by a reload at tick {tick}";
constexpr std::string_view kSeats = "Seats";
constexpr std::string_view kCollapse = "Collapse";
constexpr std::string_view kShow = "Expand";
constexpr std::string_view kDragToMove = "Drag to move";
constexpr std::string_view kDragToResize = "Drag to resize";
constexpr std::string_view kInstructionsTip =
    "The most instructions one tick used in the last {ticks} ticks, out of a tick's budget";
constexpr std::string_view kNormalSpeed = "Normal speed";
constexpr std::string_view kSpeed = "Speed {speed}";
constexpr std::string_view kIgnorePauses = "Ignore pauses";
constexpr std::string_view kEditorTyping = "Typing: Esc gives the keys back";
constexpr std::string_view kEditorClick = "Click in the text to type";
constexpr std::string_view kMorePauses = "{count} more pauses: see the console's Debug lines";
constexpr std::string_view kLabelValue = "{label}: {value}";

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

/// Returns the word of one of the game's resources in the language shown.
///
/// @param english the word, in English; empty for a resource the game lacks
/// @return its translation, or the English; empty for none
std::string resource_word(std::string_view english) {
    return english.empty() ? std::string() : lab_word(english);
}

/// Returns the panels' words in the language shown.
///
/// @param game the game's resources
/// @return the words
panels::Words panel_words(const BrainLabGame& game) {
    panels::Words words;
    words.whole_map = lab_word(kWholeMap);
    const std::array<std::string, brain_lab_resources> resources{
        resource_word(game.resources[0]), resource_word(game.resources[1])
    };
    words.columns = {
        resources[0],
        resources[1],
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
    words.graphs = {resources[0], resources[1], lab_word(kUnits), lab_word(kInstructions)};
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
    words.seats = lab_word(kSeats);
    words.collapse = lab_word(kCollapse);
    words.expand = lab_word(kShow);
    words.move = lab_word(kDragToMove);
    words.resize = lab_word(kDragToResize);
    words.instructions_tip = lab_word(kInstructionsTip);
    words.ignore_pauses = lab_word(kIgnorePauses);
    words.editor_typing = lab_word(kEditorTyping);
    words.editor_click = lab_word(kEditorClick);
    words.more_pauses = lab_word(kMorePauses);
    words.label_value = lab_word(kLabelValue);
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

/// Returns the game's speed as the clock shows it: normal, or its step from
/// normal, and the step asked for while the game has not reached it.
///
/// @param speed the match's speed
/// @return such as `Normal speed` or `Speed +2`
std::string speed_text(const BrainLabSpeed& speed) {
    const auto step = [](int32_t from_normal) {
        return (from_normal > 0 ? "+" : "") + std::to_string(from_normal);
    };
    std::string text;
    if (speed.now == 0) {
        text = lab_word(kNormalSpeed);
    } else {
        text = lab_word(kSpeed);
        constexpr std::string_view mark = "{speed}";
        const std::size_t at = text.find(mark);
        if (at != std::string::npos)
            text.replace(at, mark.size(), step(speed.now));
    }
    if (speed.wanted != speed.now)
        text += " (" + step(speed.wanted) + ")";
    return text;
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

/// The Brain Lab panels, a screen of the OA layer over the battlefield.
struct BrainLabPanelsScreen final : LayerScreen {
    /// Makes the panels for one desk.
    ///
    /// @param desk the desk
    explicit BrainLabPanelsScreen(BrainLabDesk& desk)
        : desk_(desk), words_(panel_words(desk.hooks().game)) {}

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
        BrainLabState& state = desk_.state();
        if (seen.match_layout != nullptr)
            state.panel_scale_percent = scale_percent(*seen.match_layout);
        const std::size_t seats = state.setup.seats.size();
        if (points.x == layout_.size.x && points.y == layout_.size.y && seats == layout_.seats &&
            inspecting() == laid_inspecting_ && editing() == laid_editing_ &&
            state.panel_memory_revision == laid_memory_)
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

    /// Tells whether a point lies on a panel while they show, or anywhere
    /// while a handle is dragged.
    ///
    /// @param at the point, in the screen's points
    /// @return true on a panel
    [[nodiscard]] bool covers_point(kit::Point at) const override {
        return shown() && (drag_.control != kit::no_control || panels::covers(layout_, at));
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

    /// Takes the pointer the same way pointer does; a double click on the
    /// inspector's title bar docks it at the right again.
    ///
    /// @param kind the pointer event
    /// @param button the button, 1 for the left
    /// @param at the pointer, in the screen's points
    /// @param finger_reach unused; a finger uses the same rectangles
    /// @param clicks how many presses landed as one
    /// @return what the panels did
    LayerAnswer pointer_with_clicks(
        ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach, uint8_t clicks
    ) override {
        if (shown() && kind == ScreenInputKind::pointer_down && button == SDL_BUTTON_LEFT &&
            clicks >= 2 && kit::hit(layout_.list, at) == panels::inspector_area) {
            BrainLabState& state = desk_.state();
            if (state.panel_memory.inspector_place) {
                state.panel_memory.inspector_place.reset();
                state.panel_memory.inspector_size = {};
                remember_layout();
            }
            drag_ = {};
            return LayerAnswer::redraw;
        }
        return pointer(kind, button, at, finger_reach);
    }

    /// Takes the pointer on the panels; off them it goes on to the match.
    /// A press acts at once; a press on a handle drags it until the release.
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
        if (drag_.control != kit::no_control)
            return drag(kind, at);
        const bool on_panel = panels::covers(layout_, at);
        const kit::ControlId under = on_panel ? control_at(at) : kit::no_control;
        if (kind == ScreenInputKind::pointer_move) {
            // The tip follows the text or the handle under the pointer.
            std::string tip = on_panel
                                  ? panels::tip_text(
                                        layout_,
                                        view(),
                                        words_,
                                        desk_.hooks().layer(desk_.hooks().context).screen_fonts(),
                                        at
                                    )
                                  : std::string();
            const bool tip_changed = tip != tip_;
            if (tip_changed) {
                tip_ = std::move(tip);
                tip_at_ = at;
            }
            if (under != hovered_ || tip_changed) {
                hovered_ = under;
                ++revision_;
                return on_panel ? LayerAnswer::redraw : LayerAnswer::pass;
            }
            return on_panel ? LayerAnswer::none : LayerAnswer::pass;
        }
        if (!on_panel) {
            // A press on the match hands the keys back to it.
            BrainLabState& state = desk_.state();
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
        // A press puts the tip away: what it named may move or close.
        tip_.clear();
        if (under == panels::dock_grip || under == panels::dock_split ||
            under == panels::inspector_area || under == panels::inspector_resize) {
            start_drag(under, at);
            ++revision_;
            return LayerAnswer::redraw;
        }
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
        BrainLabState& state = desk_.state();
        // The editor took its keys in shortcut; what it passed goes on.
        if (!shown() || !state.run_to_focused)
            return LayerAnswer::pass;
        if (pressed == kit::Key::escape) {
            state.run_to_focused = false;
        } else if (pressed == kit::Key::enter) {
            run();
        } else if (pressed == kit::Key::backspace) {
            // Selected digits go at once; otherwise the last one.
            if (state.run_to_selected)
                state.run_to_text.clear();
            else if (!state.run_to_text.empty())
                state.run_to_text.pop_back();
            state.run_to_selected = false;
        } else {
            return LayerAnswer::none;
        }
        ++revision_;
        return LayerAnswer::redraw;
    }

    /// While the editor's lines or its find field take the keys, hands them
    /// the keys (editor_key). While the run-to field is focused,
    /// keeps every key from the match: Enter runs, Escape leaves the field,
    /// Backspace takes a digit back, and the digits arrive as text.
    ///
    /// @param sdl_key the key
    /// @return what the panels did
    LayerAnswer shortcut(uint32_t sdl_key, uint16_t modifiers) override {
        const BrainLabState& state = desk_.state();
        if (shown() && (state.editor.focused || state.editor.find_focused))
            return desk_.editor_key(sdl_key, modifiers) ? LayerAnswer::redraw : LayerAnswer::pass;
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
    /// digits typed into the focused run-to field: the first digit replaces
    /// digits that are selected.
    ///
    /// @param utf8 the typed text
    /// @return what the panels did
    LayerAnswer text(std::string_view utf8) override {
        BrainLabState& state = desk_.state();
        if (shown() && (state.editor.focused || state.editor.find_focused))
            return desk_.editor_text(utf8) ? LayerAnswer::redraw : LayerAnswer::pass;
        if (!shown() || !state.run_to_focused)
            return LayerAnswer::pass;
        for (const char typed : utf8) {
            if (typed < '0' || typed > '9')
                continue;
            if (state.run_to_selected) {
                state.run_to_text.clear();
                state.run_to_selected = false;
            }
            if (state.run_to_text.size() < kRunDigits)
                state.run_to_text.push_back(typed);
        }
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
        const BrainLabState& state = desk_.state();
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
             kit::contains(layout_.editor_folds, at) || kit::contains(layout_.editor_scroll, at) ||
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

    /// Returns the controls while the panels show, for automation: the
    /// layout's and the inspector's part headings.
    ///
    /// @return the display list
    [[nodiscard]] kit::DisplayList display_list() const override {
        if (!shown())
            return {};
        kit::DisplayList list = layout_.list;
        const BrainLabState& state = desk_.state();
        const panels::Memory& memory = layout_.memory;
        const auto collapsed = [&memory](panels::LabPanel panel) {
            return memory.collapsed[static_cast<std::size_t>(panel)];
        };
        // A filter's and a row's state, and a panel's collapse, for automation.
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
                control.checked = desk_.viewed() == control.id - panels::seat_row;
            else if (control.id == panels::whole_map)
                control.checked = desk_.viewed() < 0;
            else if (control.id == panels::run_to_field)
                control.text = state.run_to_text;
            else if (control.id == panels::inspector_area)
                control.text = std::to_string(state.inspected);
            else if (control.id == panels::clock_state)
                control.text = view().clock;
            else if (control.id == panels::editor_find)
                control.text = state.editor.find;
            else if (control.id == panels::editor_text) {
                // The file shown and the caret's line, as path:line; the
                // lines under the pauses listed over them; checked while
                // they take the keys.
                const BrainLabBuffer* buffer = brain_lab_current(state.editor);
                control.text = buffer == nullptr ? std::string()
                                                 : buffer->path + ":" +
                                                       std::to_string(buffer->area.caret.line + 1);
                control.checked = state.editor.focused;
                const kit::Rect lines = panels::editor_lines(layout_, state.editor);
                control.rect.y = lines.y;
                control.rect.height = lines.height;
            } else if (control.id == panels::editor_folds) {
                // The folded blocks' first lines, from 1, separated by commas.
                const BrainLabBuffer* buffer = brain_lab_current(state.editor);
                std::string folded;
                if (buffer != nullptr)
                    for (const std::size_t line : buffer->folded)
                        folded += (folded.empty() ? "" : ",") + std::to_string(line + 1);
                control.text = std::move(folded);
            } else if (control.id == panels::editor_button)
                control.checked = state.editor.shown;
            else if (control.id == panels::reload_button)
                control.enabled = state.reload_offered != 0;
            else if (const std::optional<panels::LabPanel> panel = collapse_panel(control.id))
                control.checked = collapsed(*panel);
            else if (control.id == panels::ignore_pauses_box)
                control.checked = desk_.ignores_pauses();
        }
        // The pauses listed over the editor's lines, each a row a press opens.
        const BrainLabEditor& editor = state.editor;
        const std::size_t listed = brain_lab_pause_rows_shown(editor);
        for (std::size_t row = 0;
             row < listed && row < editor.pauses.size() && layout_.editor_text.width > 0;
             ++row) {
            if (editor.pauses.size() + editor.pauses_dropped > listed && row + 1 == listed)
                break;
            const BrainLabPause& pause = editor.pauses[row];
            kit::Control control;
            control.id = static_cast<kit::ControlId>(panels::editor_pause + row);
            control.rect = {
                layout_.editor_numbers.x,
                layout_.editor_text.y + static_cast<int32_t>(row) * panels::row_height,
                layout_.editor_text.x + layout_.editor_text.width - layout_.editor_numbers.x,
                panels::row_height
            };
            control.kind = kit::ControlKind::list_item;
            control.name =
                std::string(panels::screen_name) + ".editor.pause." + std::to_string(row + 1);
            control.text = pause.path + ":" + std::to_string(pause.line);
            control.focusable = false;
            list.controls.push_back(std::move(control));
        }
        for (kit::Control& section : panels::section_controls(layout_, view(), words_))
            list.controls.push_back(std::move(section));
        return list;
    }

    /// Returns the pointer's hover.
    ///
    /// @return the interaction
    [[nodiscard]] kit::Interaction interaction() const override {
        kit::Interaction interaction;
        interaction.hovered = hovered_;
        const BrainLabState& state = desk_.state();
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
        if (!desk_.running())
            return LayerAnswer::close;
        const BrainLabState& state = desk_.state();
        // The inspector and the editor opening or closing take their room,
        // or give it back; so does a panel collapsed or moved.
        if ((inspecting() != laid_inspecting_ || editing() != laid_editing_ ||
             state.panel_memory_revision != laid_memory_) &&
            layout_.size.x > 0)
            lay_out_at(layout_.size);
        const Seen seen{
            state.streams.revision(),
            shown(),
            desk_.paused(),
            state.run_to.has_value(),
            desk_.viewed(),
            state.inspection_revision,
            state.inspector_skip,
            state.editor.revision,
            state.reload_offered,
            state.reloads_made,
            state.replaying,
            desk_.hooks().speed(desk_.hooks().context).now,
            state.panel_memory_revision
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

    /// A handle being dragged: which, where the press was, and what it moved.
    struct Drag {
        kit::ControlId control{kit::no_control}; ///< the handle; no_control while none is
        kit::Point from{};                       ///< where the press was, in points
        int32_t dock_height{};                   ///< the dock's height at the press
        kit::Rect inspector{};                   ///< the inspector at the press
        bool moved{};                            ///< the pointer has gone past kDragSlop
    };

    /// Returns the panel a control collapses.
    ///
    /// @param control the control
    /// @return the panel; none for any other control
    [[nodiscard]] static std::optional<panels::LabPanel> collapse_panel(kit::ControlId control) {
        switch (control) {
        case panels::seats_collapse:
            return panels::LabPanel::seats;
        case panels::dock_collapse:
            return panels::LabPanel::dock;
        case panels::console_collapse:
            return panels::LabPanel::console;
        case panels::timeline_collapse:
            return panels::LabPanel::timeline;
        case panels::inspector_collapse:
            return panels::LabPanel::inspector;
        case panels::editor_collapse:
            return panels::LabPanel::editor;
        default:
            return std::nullopt;
        }
    }

    /// Returns the control under a point: the layout's, else an inspector
    /// part's header.
    ///
    /// @param at the point, in the screen's points
    /// @return the control; no_control for none
    [[nodiscard]] kit::ControlId control_at(kit::Point at) const {
        const kit::ControlId laid = kit::hit(layout_.list, at);
        if (laid != kit::no_control || !kit::contains(layout_.inspector_rows, at))
            return laid;
        for (const kit::Control& section : panels::section_controls(layout_, view(), words_))
            if (kit::contains(section.rect, at))
                return section.id;
        return kit::no_control;
    }

    /// Starts dragging a handle.
    ///
    /// @param control the handle: the dock's grip or split, the inspector's
    ///     title bar or its resize grip
    /// @param at where it was pressed, in the screen's points
    void start_drag(kit::ControlId control, kit::Point at) {
        BrainLabState& state = desk_.state();
        state.run_to_focused = false;
        drag_ = {};
        drag_.control = control;
        drag_.from = at;
        drag_.dock_height = layout_.dock.height;
        drag_.inspector = layout_.inspector;
    }

    /// Moves what a handle drags, and ends the drag on the release, keeping
    /// how the panels were left.
    ///
    /// @param kind the pointer event
    /// @param at the pointer, in the screen's points
    /// @return what the panels did
    LayerAnswer drag(ScreenInputKind kind, kit::Point at) {
        BrainLabState& state = desk_.state();
        panels::Memory& memory = state.panel_memory;
        const int32_t across = at.x - drag_.from.x;
        const int32_t down = at.y - drag_.from.y;
        if (std::abs(across) > kDragSlop || std::abs(down) > kDragSlop)
            drag_.moved = true;
        if (drag_.moved &&
            (kind == ScreenInputKind::pointer_move || kind == ScreenInputKind::pointer_up)) {
            const kit::Point size = layout_.size;
            if (drag_.control == panels::dock_grip &&
                !memory.collapsed[static_cast<std::size_t>(panels::LabPanel::dock)]) {
                memory.dock_height = std::max(drag_.dock_height - down, panels::least_dock);
            } else if (drag_.control == panels::dock_split && layout_.dock.width > 0) {
                memory.console_share = std::clamp(
                    (at.x - layout_.dock.x) * 100 / layout_.dock.width,
                    panels::least_console_share,
                    panels::most_console_share
                );
            } else if (drag_.control == panels::inspector_area) {
                const kit::Rect moved{
                    drag_.inspector.x + across,
                    drag_.inspector.y + down,
                    drag_.inspector.width,
                    drag_.inspector.height
                };
                memory.inspector_place = panels::place_at(size, moved);
                if (memory.inspector_size.x <= 0 &&
                    !memory.collapsed[static_cast<std::size_t>(panels::LabPanel::inspector)])
                    memory.inspector_size = {drag_.inspector.width, drag_.inspector.height};
            } else if (drag_.control == panels::inspector_resize) {
                const kit::Rect resized{
                    drag_.inspector.x,
                    drag_.inspector.y,
                    std::clamp(
                        drag_.inspector.width + across, panels::least_floating_width, size.x
                    ),
                    std::clamp(drag_.inspector.height + down, panels::least_floating_height, size.y)
                };
                memory.inspector_place = panels::place_at(size, resized);
                memory.inspector_size = {resized.width, resized.height};
            }
            ++state.panel_memory_revision;
            lay_out_at(size);
        }
        if (kind != ScreenInputKind::pointer_up)
            return LayerAnswer::redraw;
        // A dropped inspector whose right edge and top lie by its docked
        // column's docks there again.
        if (drag_.control == panels::inspector_area && memory.inspector_place) {
            const kit::Rect column = panels::docked_inspector(layout_);
            const kit::Rect& shown_rect = layout_.inspector;
            if (column.width > 0 &&
                std::abs(shown_rect.x + shown_rect.width - (column.x + column.width)) <=
                    panels::dock_snap &&
                std::abs(shown_rect.y - column.y) <= panels::dock_snap) {
                memory.inspector_place.reset();
                memory.inspector_size = {};
                ++state.panel_memory_revision;
                lay_out_at(layout_.size);
            }
        }
        if (drag_.moved)
            desk_.remember_panels();
        drag_ = {};
        ++revision_;
        return LayerAnswer::redraw;
    }

    /// Keeps how the panels were left and lays them out again.
    void remember_layout() {
        BrainLabState& state = desk_.state();
        ++state.panel_memory_revision;
        if (layout_.size.x > 0)
            lay_out_at(layout_.size);
        desk_.remember_panels();
    }

    /// Tells whether a unit is inspected, so the inspector takes its column.
    ///
    /// @return true while one is
    [[nodiscard]] bool inspecting() const { return desk_.inspected() != 0; }

    /// Tells whether the editor is open, so it takes its room.
    ///
    /// @return true while it is
    [[nodiscard]] bool editing() const { return desk_.editor_shown(); }

    /// Lays the panels out across a battlefield of a size, with the
    /// inspector's column while a unit is inspected, as the person left
    /// them.
    ///
    /// @param points the battlefield, in the panels' points
    void lay_out_at(kit::Point points) {
        laid_inspecting_ = inspecting();
        laid_editing_ = editing();
        BrainLabState& state = desk_.state();
        laid_memory_ = state.panel_memory_revision;
        layout_ = panels::lay_out(
            points,
            state.setup.seats.size(),
            words_,
            desk_.hooks().layer(desk_.hooks().context).screen_fonts(),
            laid_inspecting_,
            laid_editing_,
            state.panel_memory
        );
        // The message log keeps clear of the seat bar and the dock.
        state.panel_top_points = layout_.seat_bar.y + layout_.seat_bar.height + panels::margin;
        state.panel_bottom_points = points.y - layout_.dock.y + panels::margin;
        // The page keys and the scroll keep to the lines that show.
        state.editor.rows = layout_.editor_rows;
        if (state.editor.centre_due)
            brain_lab_centre_caret(state.editor);
        else if (BrainLabBuffer* buffer = brain_lab_current(state.editor))
            brain_lab_show_caret(*buffer, brain_lab_text_rows(state.editor));
        ++revision_;
    }

    /// Tells whether the panels show.
    ///
    /// @return true while a Brain Lab match runs and the panels are not hidden
    [[nodiscard]] bool shown() const {
        // The game menu and photo mode have the battlefield to themselves.
        const BrainLabHooks& game = desk_.hooks();
        return desk_.running() && desk_.state().panels_shown && !game.menu_open(game.context) &&
               !game.covered(game.context) && layout_.seat_bar.width > 0;
    }

    /// Returns what the panels show this frame.
    ///
    /// @return the view
    [[nodiscard]] panels::View view() const {
        const BrainLabState& state = desk_.state();
        panels::View shown_view;
        shown_view.streams = &state.streams;
        shown_view.seats = seat_views();
        shown_view.viewed = desk_.viewed();
        shown_view.console_seats = state.console_seats;
        shown_view.console_kinds = state.console_kinds;
        shown_view.console_skip =
            state.console_anchor == 0
                ? 0
                : state.streams.newer_than(
                      state.console_seats, state.console_kinds, state.console_anchor
                  );
        shown_view.paused = desk_.paused();
        const BrainLabHooks& game = desk_.hooks();
        const bool loaded = game.loaded(game.context);
        const uint32_t tick = loaded ? game.tick(game.context) : 0;
        std::string clock = with_tick(lab_word(kTickLine), tick);
        if (state.run_to)
            clock +=
                " · " +
                with_tick(lab_word(state.replaying ? kReplayingTo : kRunningTo), *state.run_to);
        else if (shown_view.paused)
            clock += " · " + lab_word(kPaused);
        if (loaded)
            clock += " · " + speed_text(game.speed(game.context));
        // From the first reload on, the match no longer repeats from its setup.
        if (state.reloads_made > 0 && !state.reloads.empty())
            clock += " · " + with_tick(lab_word(kChanged), state.reloads.front().reload.tick);
        if (!state.run_refusal.empty())
            clock += " · " + state.run_refusal;
        shown_view.clock = std::move(clock);
        shown_view.run_to = state.run_to_text;
        shown_view.run_to_focused = state.run_to_focused;
        shown_view.run_to_selected = state.run_to_selected;
        shown_view.hovered = hovered_;
        if (state.inspected != 0)
            shown_view.unit = &state.inspection;
        shown_view.inspector_skip = state.inspector_skip;
        shown_view.editor = &state.editor;
        shown_view.reload_offered = state.reload_offered != 0;
        shown_view.collapsed_sections = state.panel_memory.collapsed_sections;
        shown_view.tip = tip_;
        shown_view.tip_at = tip_at_;
        shown_view.dragged = drag_.moved ? drag_.control : kit::no_control;
        shown_view.ignore_pauses = desk_.ignores_pauses();
        for (std::size_t seat = 0; seat < state.setup.seats.size() && seat < brain_lab_stream_seats;
             ++seat) {
            const std::optional<std::filesystem::path> folder = desk_.folder_of(seat);
            if (folder && !state.editor.folder.empty() && *folder == state.editor.folder)
                shown_view.editor_seats =
                    static_cast<BrainLabSeats>(shown_view.editor_seats | (1U << seat));
        }
        return shown_view;
    }

    /// Acts on a press of a control.
    ///
    /// @param control the control pressed; no_control does nothing
    /// @param at where it was pressed, in the screen's points
    void press(kit::ControlId control, kit::Point at) {
        BrainLabState& state = desk_.state();
        BrainLabEditor& editor = state.editor;
        if (control != panels::run_to_field)
            state.run_to_focused = false;
        // A press in the editor's lines or its find field gives it the keys;
        // its buttons, its fold marks, its scroll bar, a listed pause and
        // Ignore pauses leave them where they were; a press elsewhere gives
        // them back to the match.
        const std::optional<std::size_t> pause = control == panels::editor_text
                                                     ? panels::editor_pause_at(layout_, editor, at)
                                                     : std::nullopt;
        const bool editor_button =
            control == panels::editor_save || control == panels::editor_previous ||
            control == panels::editor_next || control == panels::editor_folds ||
            control == panels::editor_scroll || control == panels::ignore_pauses_box ||
            pause.has_value();
        if (!editor_button) {
            editor.focused = control == panels::editor_text;
            editor.find_focused = control == panels::editor_find;
            ++editor.revision;
        }
        const auto every = static_cast<BrainLabSeats>((1U << layout_.seats) - 1U);
        if (const std::optional<panels::LabPanel> panel = collapse_panel(control)) {
            bool& collapsed = state.panel_memory.collapsed[static_cast<std::size_t>(*panel)];
            collapsed = !collapsed;
            remember_layout();
        } else if (
            control >= panels::section_header &&
            control < panels::section_header + static_cast<int32_t>(brain_lab_sections)
        ) {
            state.panel_memory.collapsed_sections ^=
                static_cast<BrainLabSections>(1U << (control - panels::section_header));
            // The rows hidden or shown move those under them.
            const std::size_t total = panels::inspector_lines(view(), words_).size();
            if (state.inspector_skip + layout_.inspector_row_count > total)
                state.inspector_skip =
                    total > layout_.inspector_row_count ? total - layout_.inspector_row_count : 0;
            ++state.inspection_revision;
            remember_layout();
        } else if (control == panels::editor_button) {
            if (editor.shown)
                desk_.close_editor();
            else
                std::ignore = desk_.open_editor(-1);
        } else if (control == panels::reload_button) {
            std::ignore = desk_.ask_reload();
        } else if (control == panels::editor_close) {
            desk_.close_editor();
        } else if (control == panels::editor_save) {
            std::ignore = desk_.save_editor();
        } else if (control == panels::editor_previous || control == panels::editor_next) {
            std::ignore = brain_lab_find(editor, control == panels::editor_next);
        } else if (control == panels::ignore_pauses_box) {
            desk_.ignore_pauses(!desk_.ignores_pauses());
        } else if (control == panels::editor_folds) {
            // A fold mark folds its block, or unfolds it.
            if (const std::optional<std::size_t> line = panels::editor_fold_at(layout_, editor, at))
                if (BrainLabBuffer* buffer = brain_lab_current(editor)) {
                    if (!brain_lab_unfold(*buffer, *line))
                        std::ignore = brain_lab_fold(*buffer, *line);
                    brain_lab_show_caret(*buffer, brain_lab_text_rows(editor));
                    ++editor.revision;
                }
        } else if (control == panels::editor_scroll) {
            if (const std::optional<std::size_t> top =
                    panels::editor_scroll_at(layout_, editor, at))
                if (BrainLabBuffer* buffer = brain_lab_current(editor)) {
                    buffer->area.top = *top;
                    brain_lab_scroll_lines(*buffer, 0, brain_lab_text_rows(editor));
                    ++editor.revision;
                }
        } else if (pause) {
            // A listed pause opens its line.
            const BrainLabPause listed = editor.pauses[*pause];
            if (listed.line > 0)
                std::ignore = desk_.open_source(listed.seat, listed.path, listed.line);
        } else if (control == panels::editor_files) {
            if (const std::optional<std::size_t> file = panels::editor_file_at(layout_, editor, at))
                std::ignore = desk_.open_file(editor.files[*file], 0);
        } else if (control == panels::timeline_area) {
            // A mark or a column of the timeline runs the match to its tick,
            // playing it again from its start for a tick already passed.
            if (const std::optional<uint32_t> tick = panels::timeline_tick_at(layout_, view(), at))
                std::ignore = desk_.run_to(*tick);
        } else if (control == panels::console_area) {
            // A line that names a brain's source opens the editor there.
            if (const BrainLabLine* line = panels::console_line_at(
                    layout_, view(), at, desk_.hooks().layer(desk_.hooks().context).screen_fonts()
                ))
                if (const std::optional<BrainLabSource> source = brain_lab_source_of(line->text))
                    std::ignore = desk_.open_source(line->seat, source->path, source->line);
        } else if (control == panels::editor_text) {
            if (const std::optional<kit::AreaPlace> place = panels::editor_place(
                    layout_, editor, at, desk_.hooks().layer(desk_.hooks().context).screen_fonts()
                ))
                if (BrainLabBuffer* buffer = brain_lab_current(editor)) {
                    kit::area_place(buffer->area, *place);
                    ++editor.revision;
                }
        } else if (control == panels::whole_map) {
            desk_.show_view(-1);
        } else if (control == panels::inspector_close) {
            desk_.inspect(0);
        } else if (control == panels::pause_button) {
            desk_.set_paused(!desk_.paused());
        } else if (control == panels::step_button) {
            std::ignore = desk_.step();
        } else if (control == panels::run_to_field) {
            // The field takes the keys with its digits selected: typing replaces them.
            state.run_to_focused = true;
            state.run_to_selected = true;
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
            desk_.show_view(control - panels::seat_row);
        }
    }

    /// Runs to the tick in the run-to field.
    void run() {
        BrainLabState& state = desk_.state();
        uint32_t tick = 0;
        if (!read_tick(state.run_to_text, tick))
            return;
        state.run_to_focused = false;
        std::ignore = desk_.run_to(tick);
    }

    /// Scrolls the console: back in time for a positive count, forward for
    /// a negative one. Scrolled forward past the newest line, it follows
    /// the newest again.
    ///
    /// @param lines how many lines
    void scroll(int32_t lines) {
        BrainLabState& state = desk_.state();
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
        BrainLabState& state = desk_.state();
        const std::size_t total = panels::inspector_lines(view(), words_).size();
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
        BrainLabEditor& editor = desk_.state().editor;
        if (files) {
            const std::size_t total = editor.files.size();
            const auto most = static_cast<int64_t>(
                total > layout_.editor_file_rows ? total - layout_.editor_file_rows : 0
            );
            editor.files_skip = static_cast<std::size_t>(
                std::clamp<int64_t>(static_cast<int64_t>(editor.files_skip) - rows, 0, most)
            );
        } else if (BrainLabBuffer* buffer = brain_lab_current(editor)) {
            // By shown lines: a folded block scrolls as one.
            brain_lab_scroll_lines(*buffer, rows, brain_lab_text_rows(editor));
        }
        ++editor.revision;
    }

    /// Returns each seat as the panels show it: its number and player, and
    /// its colour.
    ///
    /// @return the seats, in player order
    [[nodiscard]] std::vector<panels::SeatView> seat_views() const {
        std::vector<panels::SeatView> views;
        if (!desk_.running())
            return views;
        const BrainLabHooks& game = desk_.hooks();
        const BrainLabSetup& setup = desk_.state().setup;
        for (std::size_t seat = 0; seat < setup.seats.size() && seat < brain_lab_stream_seats;
             ++seat) {
            panels::SeatView shown_seat;
            const BrainLabSeat& chosen = setup.seats[seat];
            shown_seat.brain = !brain_lab_seat_builtin(chosen.brain);
            const BrainLabSeatFace face = game.face(game.context, static_cast<uint8_t>(seat));
            std::string who = face.name;
            if (!shown_seat.brain) {
                who = lab_word(kBuiltIn);
                if (game.game.built_in_levels)
                    who += " · " + level_word(chosen.level);
            }
            shown_seat.name = std::to_string(seat + 1) + " " + who;
            shown_seat.colour = {face.colour[0], face.colour[1], face.colour[2]};
            views.push_back(std::move(shown_seat));
        }
        return views;
    }

    BrainLabDesk& desk_;                      ///< the desk the panels are of
    panels::Words words_{};                   ///< the words, in the language shown when they opened
    panels::Layout layout_{};                 ///< where everything is
    kit::ControlId hovered_{kit::no_control}; ///< the control under the pointer
    uint64_t revision_{1};                    ///< changes with what is drawn
    bool laid_inspecting_{};                  ///< the layout has the inspector's column
    bool laid_editing_{};                     ///< the layout has the editor
    uint64_t laid_memory_{};                  ///< the panel memory's revision the layout has
    Drag drag_{};                             ///< the handle being dragged
    std::string tip_{};                       ///< the tip under the pointer; empty for none
    kit::Point tip_at_{};                     ///< where the pointer was as the tip was asked for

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
        int32_t speed{};                ///< the game's speed
        uint64_t memory{};              ///< the panel memory's revision
        /// Tells whether two are the same.
        ///
        /// @return true when every field is
        bool operator==(const Seen&) const = default;
    };

    Seen seen_{}; ///< what the last tick saw
};

} // namespace

void BrainLabDesk::open_panels() {
    if (!running() || !hooks_.windowed(hooks_.context))
        return;
    // How the person left the panels, read once a run.
    if (!state_.panel_memory_read) {
        state_.panel_memory_read = true;
        const std::string kept = hooks_.preference(hooks_.context, brain_lab_panels::memory_key);
        if (!kept.empty())
            state_.panel_memory = brain_lab_panels::memory_of(kept);
        ++state_.panel_memory_revision;
    }
    oa::ui::oa_layer::OaLayer& layer = hooks_.layer(hooks_.context);
    if (layer.find(brain_lab_panels::screen_name) != nullptr || layer.screen_fonts() == nullptr)
        return;
    layer.push(std::make_unique<BrainLabPanelsScreen>(*this));
}

std::array<int32_t, 2> BrainLabDesk::panel_rows() const noexcept {
    if (!running() || !hooks_.windowed(hooks_.context) || !state_.panels_shown ||
        hooks_.menu_open(hooks_.context) || hooks_.covered(hooks_.context))
        return {0, 0};
    const int64_t percent = std::max(state_.panel_scale_percent, int32_t{100});
    const auto pixels = [percent](int32_t points) {
        return static_cast<int32_t>(std::max<int64_t>(points, 0) * percent / 100);
    };
    return {pixels(state_.panel_top_points), pixels(state_.panel_bottom_points)};
}

void BrainLabDesk::remember_panels() {
    keep(
        brain_lab_panels::memory_key,
        brain_lab_panels::memory_text(state_.panel_memory),
        "the panels' layout"
    );
}

} // namespace oa::app
