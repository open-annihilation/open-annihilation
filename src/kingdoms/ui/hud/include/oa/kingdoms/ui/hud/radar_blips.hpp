// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The radar's start and its effect object.
#pragma once

#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/sim/core/radar.hpp"

#include <cstddef>
#include <memory>
#include <string_view>

namespace oa::kingdoms::ui::hud {

using RadarPanel = sim::core::tick::RadarPanel;

using Radar = sim::core::tick::Radar;
using sim::core::tick::radar_styles;

/// Acquires a new radar record, or returns null on allocation failure.
using RadarAllocator = std::unique_ptr<Radar> (*)(void* context);

/// Returns the battle map for this match, allocating it on the first request.
/// @param[in,out] slot owns the map for the lifetime of the match
/// @param allocate optional allocator, defaults to a nonthrowing allocation
/// @param context state for allocate
/// @return the stored map, or null when allocation failed
[[nodiscard]] Radar* render_effect_singleton(
    std::unique_ptr<Radar>& slot, RadarAllocator allocate = nullptr, void* context = nullptr
);

/// Display and archive operations needed when opening the battle map.
/// Each operation is required when reached.
struct RadarLoad {
    void* context{};
    /// Set the display rectangles and fit the view to the map.
    void (*rectangles)(void* context, Radar& radar){};
    /// Rebuild the picture and its mapped and final surfaces.
    void (*pictures)(void* context, Radar& radar){};
    /// Return the archive slot or zero on failure.
    oa_ref32 (*load)(void* context, std::string_view path){};
    /// Look up a sequence by name, returning zero if missing.
    oa_ref32 (*find)(void* context, oa_ref32 archive, std::string_view name){};
};

/// Opens the small battle map and starts blinking its unit markers.
/// @param[in,out] radar match display and simulation countdown
/// @param source display and animation services
void render_load_radar_blips(Radar& radar, const RadarLoad& source);

} // namespace oa::kingdoms::ui::hud
