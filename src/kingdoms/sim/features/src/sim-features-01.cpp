// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Moving one feature-animation record from the list that holds it onto another.

#include "oa/kingdoms/sim/features.hpp"

#include "oa/sim/feature_lists.hpp"

namespace oa::kingdoms::sim::features {

namespace {

constexpr int32_t searched_heads = 3;

static_assert(feature_link_none == oa::sim::feature_lists::empty_link);
static_assert(pool_not_implemented.empty());

} // namespace

void sim_unlink_feature_slot(
    FeatureAnimation* records, int32_t slot, int32_t* destination, KingdomsGame& game
) noexcept {
    // Active, then settled, then free. The free head is unsigned and is read
    // and written here as a signed index. A slot is indexed as it is given.
    int32_t* const heads[searched_heads] = {
        &(game.*active_list),
        &(game.*settled_list),
        reinterpret_cast<int32_t*>(&(game.*free_list)),
    };
    constexpr bool check_slot = false;
    oa::sim::feature_lists::move_slot(
        records,
        slot,
        destination,
        heads,
        searched_heads,
        static_cast<uint32_t>(OA_KINGDOMS_FEATURE_ANIM_COUNT),
        check_slot
    );
}

} // namespace oa::kingdoms::sim::features
