// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/profile_data_layout.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

namespace oa::app {

data::defs::DataLayout data_layout_of(const data::mod_profile::ModProfile* profile) {
    data::defs::DataLayout layout{};
    if (profile == nullptr)
        return layout;
    const auto& directories = profile->layout.directories;
    using data::defs::DataDirectory;
    const auto set = [&](DataDirectory directory, const std::string& name) {
        layout.directories[static_cast<std::size_t>(directory)] = name;
    };
    set(DataDirectory::units, directories.units);
    set(DataDirectory::weapons, directories.weapons);
    set(DataDirectory::gamedata, directories.gamedata);
    set(DataDirectory::ai, directories.ai);
    set(DataDirectory::guis, directories.guis);
    set(DataDirectory::unitpics, directories.unitpics);
    set(DataDirectory::download, directories.download);
    layout.unit_extension = profile->layout.file_extensions.unit_definition;
    layout.map_units_section = profile->layout.map_units_section;
    // The unit files' build version is the game's network version, held to
    // the largest version a unit file's gate can compare.
    const auto version_byte = [](int32_t value) {
        return static_cast<int8_t>(std::clamp(value, 0, int32_t{INT8_MAX}));
    };
    layout.build_version = {
        version_byte(profile->identity.network_version[0]),
        version_byte(profile->identity.network_version[1])
    };
    layout.side_names = profile->identity.side_names;
    layout.watcher_side_frame =
        static_cast<uint8_t>(std::clamp(profile->identity.watcher_side_frame, 0, 63));
    const auto side_bits = [](const auto& sides) {
        uint32_t bits = 0;
        for (uint16_t at = 0; at < sides.count; ++at)
            if (sides.items[at] >= 0 && sides.items[at] < 32)
                bits |= 1U << static_cast<uint32_t>(sides.items[at]);
        return bits;
    };
    layout.skirmish_hidden_sides = side_bits(profile->identity.skirmish_hidden_sides);
    layout.battle_room_hidden_sides = side_bits(profile->identity.battle_room_hidden_sides);
    layout.computer_player_sides = side_bits(profile->identity.computer_player_sides);
    return layout;
}

} // namespace oa::app
