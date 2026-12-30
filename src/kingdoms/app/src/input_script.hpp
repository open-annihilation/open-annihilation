// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The device events a run reads from the file --input-events names, and the
// frames they are given at. Each event is one of an input request's
// (oa/app/automation input_events.hpp), so a file holds what the automation
// endpoint's client would send, step by step.
#pragma once

#include "input_events.hpp"
#include "input_steps.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {

/// The events given just before one frame is drawn, or one tick is played.
using oa::app::automation::InputStep;

/// A seat's displayed statistics are independent of its surviving army.
struct SkirmishStanding {
    std::string name{};
    std::string side{};
    uint8_t colour{};
    uint32_t built{};
    int16_t kills{};
    int16_t losses{};
    int32_t score{};
    uint32_t ticks{};
};

/// Surviving units in a two-seat skirmish at the end of play.
struct SkirmishFinish {
    std::string side{};
    uint16_t local_units{};
    uint16_t enemy_units{};
    std::string map{"Castle"};
    uint32_t tick{};

    std::optional<std::array<SkirmishStanding, 2>> players{};
};

/// A player order issued after a given number of ticks, before the next tick.
/// The slot belongs to the local player. Coordinates are map cells.
struct MatchMove {
    uint32_t tick{};
    uint32_t slot{};
    int32_t x{};
    int32_t z{};
    /// A product name requests mobile construction at the point instead of a move.
    std::string build{};
    bool self_destruct{};
    /// Turns the unit on, as its Active button does: a gate opens.
    bool activate{};
    /// Cloaks the unit, as its Cloak button does.
    bool cloak{};
    /// A unit slot the order attacks instead of moving to the cell.
    uint32_t target{};
    /// A transport unloads what it carries at the cell instead of moving there.
    bool unload{};
    /// Sets fire to the feature anchored at the cell. No unit takes the order.
    bool light{};
    /// Works the feature at the cell, as the Reclaim button does: the unit
    /// raises it, animates it or takes it off the map.
    bool clear{};
    /// The other corner of the area to clear, when the order is for an area.
    bool area{};
    int32_t to_x{};
    int32_t to_z{};
    /// Attacks the ground at the cell, whoever stands there.
    bool strike{};
    /// The target slot is a friend to guard, not an enemy.
    bool guard{};
};

/// Names from the installed side table, in seat order.
struct SkirmishSides {
    std::string player{};
    std::string computer{};
    /// A computer plays the first seat too.
    bool both_computers{};
};

/// The steps of a file, or why it cannot be read.
struct InputScript {
    /// Which of the two installed main menus opens.
    bool earlier_menu{false};
    /// F2 at the main menu shows a battle menu with no battle under it, for a check of its panels.
    bool battle_menu_preview{false};
    /// Installed setup screen requested at the start of the run.
    std::string setup{};
    /// Optional final positions to resume at the skirmish finish wait.
    std::optional<SkirmishFinish> skirmish{};
    /// Override the two default skirmish seats together.
    std::optional<SkirmishSides> sides{};
    /// Use the battle room's marker draw unless a script chooses the start rule.
    std::optional<bool> random_start_locations{};
    /// Optional message box over the starting menu, with a string id or literal text.
    std::string dialog{};
    std::string message{};
    std::string language{};
    /// Unit slot at the centre of a battle snapshot, viewed by its owner.
    std::optional<std::size_t> view_unit{};
    /// Display the viewer's damage bars on the battlefield.
    bool show_damage{};
    /// Report where the ground's tiles meet in a turned view's picture.
    bool tile_edges{};
    /// Report where every picture of a battle shows the map's middle.
    bool view_places{};
    /// Report every text the modern fonts draw, and how each fits its box.
    bool list_texts{};
    /// Leave the view as it is where a check of the live renderer turns it.
    bool from_above{};
    /// Turn the view all the way round after the last frame, at this zoom.
    std::optional<float> full_turn{};
    /// Instead of all the way round, move that view a little and let it rest,
    /// so many times.
    int camera_stops{};
    /// Add visible local units to the selection before drawing the last frame.
    bool select_visible{};
    /// The steps, their frames rising.
    std::vector<InputStep> steps{};
    /// Play every requested tick, also those after the match has its result.
    bool play_past_end{};
    /// Optional match orders in tick order, independent of menu frame numbers.
    std::vector<MatchMove> moves{};
    /// Optional pointer and key events for a match the menus start, each step at
    /// a match tick rather than a menu frame.
    std::vector<InputStep> battle{};
    /// Empty when the file was read; otherwise what is wrong with it.
    std::string problem{};
};

/// Reads the steps of an input file.
///
/// The file is the JSON object every game reads, with its list of `steps`
/// (oa::app::automation::read_input_steps). A `menu` of `mainmenu` opens
/// the earlier screen instead of the usual `mainmenu1`. An optional `battle`
/// list holds steps like `steps` with a `tick` in place of the frame: the
/// events reach a match the menus start with `--match-ticks`, at that tick.
///
/// @param text the file's text
/// @return the steps, or the reason they cannot be read
[[nodiscard]] InputScript read_input_script(std::string_view text);

} // namespace oa::kingdoms::app
