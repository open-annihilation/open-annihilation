// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GET MAP in the battle room: what a joiner without the host's pack map is
// offered, decided from the host's presence record, the packs this machine
// has installed and what its registries offer, and the one line that says
// so. Everything here is pure; the application draws the button, its line
// and the download's bar on the OA layer, anchored to the battle room's map
// name (multiplayer_battle_room_map).
#pragma once

#include "oa/ui/library/room_packages.hpp"
#include "oa/ui/frontend_multiplayer/lobby.hpp"
#include "oa/ui/frontend_multiplayer/panel.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace oa::ui::frontend_multiplayer {

/// The battle room as a joiner sees the host's map.
struct BattleRoomMap {
    std::string host_map;              ///< the host's map name, read within its field
    std::optional<HostPack> host_pack; ///< the map pack the host's stored record names
    /// The MAPNAME label's rectangle on the 640 by 480 frame: its panel
    /// control's, moved by the screen's offset.
    int32_t label_x{}, label_y{}, label_width{}, label_height{};
    bool joiner{}; ///< this machine does not host
};

/// Reads the host's map in a battle room: the host slot's map name, the map
/// pack of the record its player last sent (lobby_presence_record, decoded),
/// and the MAPNAME control's rectangle.
///
/// @param lobby the battle room's lobby
/// @param panel the battle room's panel
/// @param offset_x columns the panel's controls move on the frame
/// @param offset_y rows they move
/// @param[out] out the map; reset first
/// @return false when no host slot is found or the panel has no MAPNAME
bool battle_room_map(
    Lobby& lobby, const Panel& panel, int32_t offset_x, int32_t offset_y, BattleRoomMap* out
) noexcept;

/// Reads the host's map in the battle room that shows (battle_room_map).
///
/// @param[out] out the map; reset first; null reads nothing
/// @return false while the battle room is not shown, a dialog covers it,
///     or battle_room_map finds no host or label
bool multiplayer_battle_room_map(BattleRoomMap* out) noexcept;

} // namespace oa::ui::frontend_multiplayer
