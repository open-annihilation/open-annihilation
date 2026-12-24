// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map selection's picture (Runtime::MapPictureState): the minimap of the
// selected map's TNT, the picture fitted from it for the MAPPIC gadget, and
// the picture handles the map modal holds. runtime_skirmish_host.cpp loads,
// fits, draws and releases it.
#pragma once

#include "oa/app/runtime.hpp"
#include "oa/formats/tnt.hpp"

#include <cstdint>
#include <vector>

namespace oa::app {

struct Runtime::MapPictureState {
    map_modal::PictureHandle handle{};   // the picture the map modal holds
    uintptr_t next_handle = 0;           // the last handle a load gave out
    oa::formats::tnt::Minimap minimap{}; // the selected map's; empty when it has none
    std::vector<uint8_t> fitted;         // palette indices, as large as MAPPIC
    int32_t fitted_width = 0;
    int32_t fitted_height = 0;
};

} // namespace oa::app
