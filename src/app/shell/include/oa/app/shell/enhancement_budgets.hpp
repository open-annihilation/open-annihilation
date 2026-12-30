// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the graphics enhancements may cost on the machine the game runs on.
// Both games read their budgets here. The enhancements whose cost does not
// follow the machine's memory state it where they are drawn: the samples of
// Enhanced anti-aliasing (render_policy::fit_supersample_factor and the
// memory guard; model::supersample_max_samples for the processor's), the
// sun's mask (gpu_world::sun_shadow_grid_limit) and a large map's ground
// (gpu_world::terrain_budget). docs/settings.md lists them all, with the
// setting of each and what is drawn without it.
#pragma once

#include <cstdint>

namespace oa::app {

/// One part in this many of a machine's memory may hold the pictures and
/// models of the installed graphics packs.
inline constexpr uint64_t graphics_pack_share = 8;

/// Returns the most bytes of pictures and models the installed graphics
/// packs may hold on a machine, all packs together.
///
/// An eighth of its memory, 32 MiB of 256 MiB, and never more than a lookup
/// stores (materials::max_installed_bytes), which 4 GiB reaches. A picture
/// or model past it is not read, and the game draws its own in its place.
///
/// @param physical_memory installed memory in bytes; 0 when not known, which
///     is given the most
/// @return bytes
[[nodiscard]] uint64_t graphics_pack_budget(uint64_t physical_memory) noexcept;

} // namespace oa::app
