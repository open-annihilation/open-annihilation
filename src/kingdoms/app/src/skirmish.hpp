// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/ota.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/present/surface.hpp"

#include <cstddef>
#include <iosfwd>
#include <string>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::app {

/// Checks the two seats, definitions and empty unit pool before match start.
///
/// @param store the mounted installation
/// @param metadata map description
/// @param terrain decoded Kingdoms map
/// @param first local start marker in cells
/// @param second computer start marker in cells
/// @param ticks number of ticks requested after placement
/// @param[out] frame the loading dialog during setup
/// @param[out] out setup facts, digest and pending calls
/// @return a data error, empty when setup was checked
[[nodiscard]] std::string check_skirmish(
    AssetStore& store,
    const formats::ota::MapMetadata& metadata,
    const formats::tnt::Map& terrain,
    const formats::ota::MapMarker& first,
    const formats::ota::MapMarker& second,
    std::size_t ticks,
    present::surface::Frame& frame,
    std::ostream& out
);

} // namespace oa::kingdoms::app
