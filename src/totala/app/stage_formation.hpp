// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A stage's formation line: a block of units of one type placed by one
// line, where as many place lines would place them.
#pragma once

#include <array>
#include <cstdint>
#include <istream>
#include <string>
#include <utility>

namespace oa::app {

/// The most units one formation line places.
inline constexpr uint32_t max_formation_units = 65'535;
/// The farthest apart, in map pixels, a formation spaces its units.
inline constexpr int32_t max_formation_spacing = 4'096;

/// What `formation PLAYER TYPE COUNT X Z COLUMNS SPACING [FACING]` says: COUNT
/// units of TYPE for PLAYER in rows of COLUMNS, the first at map pixel X, Z,
/// each SPACING map pixels from the one before it across, and each row
/// SPACING map pixels below the one before it. The last row may be short.
struct StageFormation {
    int32_t player = -1;  ///< the player the units are placed for
    std::string type;     ///< the units' type, as a place line names it
    uint32_t count{};     ///< the units the line places, 1 to max_formation_units
    int32_t x{};          ///< the first unit's map pixel across
    int32_t z{};          ///< and down
    uint32_t columns{};   ///< the units in each row, 1 or more
    int32_t spacing{};    ///< map pixels between neighbours, 1 to max_formation_spacing
    std::string facing{}; ///< the facing word, as a place line's; empty for the default
};

/// Reads a formation line's words after the word `formation`.
///
/// The player, the type and the facing are only read: the runtime checks
/// them against the match as it checks a place line's.
///
/// @param line the words after `formation`
/// @param[out] formation the line's values; unchanged when it is refused
/// @param[out] error why the line is refused
/// @return true when the line has every value, each within its range, and
///         nothing after the facing
inline bool
read_stage_formation(std::istream& line, StageFormation& formation, std::string& error) {
    constexpr const char* form = "formation takes PLAYER TYPE COUNT X Z COLUMNS SPACING [FACING]";
    StageFormation read;
    int64_t count{};
    int64_t columns{};
    int64_t spacing{};
    if (!(line >> read.player >> read.type >> count >> read.x >> read.z >> columns >> spacing)) {
        error = form;
        return false;
    }
    if (count < 1 || count > max_formation_units) {
        error = "a formation places 1 to " + std::to_string(max_formation_units) + " units";
        return false;
    }
    if (columns < 1 || columns > max_formation_units) {
        error = "a formation's rows hold 1 to " + std::to_string(max_formation_units) + " units";
        return false;
    }
    if (spacing < 1 || spacing > max_formation_spacing) {
        error = "a formation spaces its units 1 to " + std::to_string(max_formation_spacing) +
                " map pixels apart";
        return false;
    }
    if (line >> read.facing; !(line >> std::ws).eof()) {
        error = form;
        return false;
    }
    read.count = static_cast<uint32_t>(count);
    read.columns = static_cast<uint32_t>(columns);
    read.spacing = static_cast<int32_t>(spacing);
    formation = std::move(read);
    return true;
}

/// Returns the map pixel a formation places one of its units at.
///
/// @param formation the formation
/// @param index the unit's place in the formation, from 0
/// @return its map pixel across and down
[[nodiscard]] inline std::array<int64_t, 2>
formation_point(const StageFormation& formation, uint32_t index) noexcept {
    return {
        int64_t{formation.x} + int64_t{index % formation.columns} * formation.spacing,
        int64_t{formation.z} + int64_t{index / formation.columns} * formation.spacing
    };
}

/// Returns the farthest map pixel across and down any of a formation's
/// units stands at: the last column of its widest row, and its last row.
///
/// @param formation the formation
/// @return the map pixel
[[nodiscard]] inline std::array<int64_t, 2>
formation_far_corner(const StageFormation& formation) noexcept {
    const uint32_t widest =
        formation.count < formation.columns ? formation.count : formation.columns;
    return {
        int64_t{formation.x} + int64_t{widest - 1} * formation.spacing,
        int64_t{formation.z} +
            int64_t{(formation.count - 1) / formation.columns} * formation.spacing
    };
}

} // namespace oa::app
