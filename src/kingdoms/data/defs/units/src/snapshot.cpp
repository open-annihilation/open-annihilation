// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_units/snapshot.hpp"

#include <cstddef>

namespace oa::kingdoms::data::defs_units {

void store_unit_snapshot(UnitSnapshot& snapshot, std::span<const KingdomsUnitDef> units) noexcept {
    snapshot.restored = 0;
    const auto bytes = std::as_bytes(units);
    if (bytes.size() > snapshot.storage.size()) {
        snapshot.image = {};
        return;
    }
    auto image = snapshot.storage.first(bytes.size());
    for (std::size_t i = 0; i < bytes.size(); ++i)
        image[i] = static_cast<uint8_t>(std::to_integer<uint8_t>(bytes[i]) + i);
    snapshot.image = image;
}

void discard_unit_snapshot(UnitSnapshot& snapshot) noexcept {
    snapshot.image = {};
    snapshot.last_check = 0;
}

} // namespace oa::kingdoms::data::defs_units
