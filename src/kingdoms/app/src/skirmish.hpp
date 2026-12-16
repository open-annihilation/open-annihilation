// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/ota.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <optional>
#include <span>
#include <string>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::present::surface {
class Frame;
}

namespace oa::kingdoms::sim::scenario {
struct ActiveMapScript;
}

namespace oa::kingdoms::ui::frontend::messages {
struct InterfaceSettings;
}

namespace oa::kingdoms::app {

struct GroundPicture;

struct BattleKeyboard;

/// Returns the map script's defeat sweep policy for a plain skirmish.
[[nodiscard]] uint8_t skirmish_map_sweep(const sim::scenario::ActiveMapScript& script) noexcept;

/// Restores the local interface defaults before snapping the game clock.
/// @param[in,out] options keeps its operations and live speed
void reset_skirmish_interface(ui::frontend::messages::InterfaceSettings& options) noexcept;

/// Fixed rules shared by the battle room and the headless check.
/// @return the standard two-seat skirmish settings
[[nodiscard]] const KingdomsMatchSettings& skirmish_settings() noexcept;

/// Dispatches the frame event for the fixed skirmish.
/// @param script the active map script
/// @return true for the plain map whose frame event leaves the holder unchanged
[[nodiscard]] bool tick_skirmish_map(const sim::scenario::ActiveMapScript& script) noexcept;

/// Checks the assigned slot window after placement.
/// @param seat player receiving the start
/// @param slots complete match pool, including slot zero
/// @param type commander number in the selected catalogue
/// @return whether the seat has a living commander of that type
[[nodiscard]] bool has_live_commander(
    const KingdomsPlayer& seat, std::span<const KingdomsUnit> slots, uint32_t type
) noexcept;

/// Checks the two seats, definitions and empty unit pool before match start.
///
/// @param store the mounted installation
/// @param keyboard live keys from the window or input script
/// @param terrain_path mounted terrain name for the mission
/// @param metadata map description
/// @param terrain decoded Kingdoms map
/// @param first local start marker in cells
/// @param second computer start marker in cells
/// @param display_width width of the battle display in pixels
/// @param display_height height of the battle display in pixels
/// @param ticks number of ticks requested after placement
/// @param[out] loading_frame the loading dialog during setup
/// @param[out] picture selected renderer and output pixels, null without a presenter
/// @param[out] snapshot last desktop drawn, null for simulation alone
/// @param[out] out setup facts, digest and pending calls
/// @param[out] completed whether both starting units and the entire tick budget were verified
/// @param seed explicit seed for both generators, including zero
/// @param give_orders send the local commander toward the middle of the map
/// @param trace_digest destination for the tick trace, empty for none
/// @return a data error, empty when setup was checked
[[nodiscard]] std::string check_skirmish(
    BattleKeyboard& keyboard,
    AssetStore& store,
    const std::string& terrain_path,
    const formats::ota::MapMetadata& metadata,
    const formats::tnt::Map& terrain,
    const formats::ota::MapMarker& first,
    const formats::ota::MapMarker& second,
    uint32_t display_width,
    uint32_t display_height,
    std::size_t ticks,
    present::surface::Frame& loading_frame,
    std::optional<present::surface::Frame>* snapshot,
    std::ostream& out,
    bool& completed,
    std::optional<uint32_t> seed,
    const std::filesystem::path& trace_digest,
    bool give_orders = false,
    GroundPicture* picture = nullptr
);

} // namespace oa::kingdoms::app
