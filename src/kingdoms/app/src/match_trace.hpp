// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Per-tick Kingdoms state in the shared match stream.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"

#include <iosfwd>
#include <span>

namespace oa::kingdoms::app {

/// A read-only view at the start of one simulation tick.
struct TickSample {
    const KingdomsGame& game;
    std::span<const KingdomsUnit> units;
    std::span<const KingdomsPlayerPool> pools;
    const sim::combat::ShotPool& shots;
    uint32_t generator{};
    uint32_t runtime_seed{};
};

/// Writes one match sample and reports every hundredth tick. Missing pool
/// storage or a failed write invalidates the stream.
///
/// @param sample active records before the unit walk
/// @param seed initial seed, including zero
/// @param first write the header before this sample
/// @param stream binary trace, or null for the periodic report alone
/// @param[out] report destination of the periodic summaries
/// @return whether the requested output was produced
[[nodiscard]] bool write_match_tick(
    const TickSample& sample, uint32_t seed, bool first, std::ostream* stream, std::ostream& report
);

} // namespace oa::kingdoms::app
