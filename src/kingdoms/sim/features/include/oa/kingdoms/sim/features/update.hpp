// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Per-tick feature simulation.
#pragma once

#include "oa/kingdoms/sim/features/events.hpp"
#include "oa/kingdoms/sim/features/scan.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/sim/sprite_animation.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::features {

/// Writable model and its resolved root, inline pieces and attached effect.
struct FeatureModelState {
    script::calls::PieceMachine* machine{};
    script::calls::ScriptPiece* root{};
    std::span<script::calls::ScriptPiece> pieces{};
    oa_ref32 effect{};
};

/// Match services required by active features. The view of the definitions
/// in events.objects points into the same storage as definitions.
struct FeatureUpdate {
    FeatureEvents& events;
    std::span<KingdomsFeature> definitions;
    FeatureScan scan{};
    void* context{};
    /// Resolves a placed model and the effect it owns.
    FeatureModelState (*model)(void*, oa_ref32){};
    /// Advances an effect attached to a feature or its model.
    void (*advance)(void*, oa_ref32){};
    /// Creates an empty effect list with the supplied capacity, or returns zero.
    oa_ref32 (*create_effect)(void*, uint32_t capacity){};
    /// Adds a puff of smoke to the feature's effect list.
    void (*smoke)(
        void*,
        oa_ref32 effect,
        int32_t count,
        const map::CellPoint&,
        int32_t period,
        int32_t kind,
        int32_t steam
    ){};
    /// Optional: scans the features heard, for a match whose players hear
    /// another view than the battle's. Without it, `scan` is run once.
    void (*hear)(FeatureUpdate& update){};
};

/// Advances shared picture cursors, ambient sounds and the active feature
/// list. A moving model settles, sinks or is removed. A burning picture
/// can light its neighbours before giving way to its burnt form.
///
/// @param[in,out] update match, mutable definitions, sound and effect services
/// @quirk A newly expired feature takes its first sinking step immediately.
/// The next link is saved before any action that can move or remove a slot.
void net_tick_map_features(FeatureUpdate& update);

} // namespace oa::kingdoms::sim::features
