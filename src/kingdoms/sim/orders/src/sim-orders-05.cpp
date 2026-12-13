// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choosing a builder squad, rolling its budgets, and ticking one builder.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::orders {
namespace {

/// Slots walked, from 1 through this index.
constexpr int32_t k_slot_last = 20;

/// Seats scanned for a rival unit limit.
constexpr int32_t k_seat_count = 10;

/// A seat whose index byte equals this is not a rival.
constexpr uint8_t k_skipped_seat_index = 10;

/// Floor of the rival unit limit before any seat raises it.
constexpr int32_t k_limit_floor = 10;

/// Wake draw, then the margin added before the simulation tick.
constexpr int32_t k_wake_bound = 0x1e;
constexpr int32_t k_wake_margin = 0xf;

/// Divisor of the seat's build count. Mode 1 uses the smaller one.
constexpr int32_t k_divisor_wide = 0x14;
constexpr int32_t k_divisor_other = 0x1e;

/// Smallest draw bound. A smaller quota or quotient uses this instead.
constexpr int32_t k_draw_floor = 2;

/// A budget above this is replaced. The compare is strict.
constexpr int32_t k_budget_cap = 0x32;

/// Added to the replacement draw.
constexpr int32_t k_budget_base = 0x29;

/// Cell coordinate to a world position: shift, then add the bias.
constexpr int32_t k_cell_shift = 20;
constexpr uint32_t k_cell_bias = 0x80000u;

/// Health must reach this fraction of maximum damage, compared unsigned.
constexpr uint32_t k_health_num = 3u;
constexpr uint32_t k_health_shift = 2u;

/// Draw that gates the extra budget adds.
constexpr int32_t k_add_gate = 4;

/// Draw that gates the second category-4 add.
constexpr int32_t k_add_gate_second = 3;

/// Wide multiply gates, then the middle and last gates of each budget.
constexpr int32_t k_wide_gate_cat4 = 0x3c;
constexpr int32_t k_wide_gate_later = 0x64;
constexpr int32_t k_mid_gate_cat4 = 6;
constexpr int32_t k_mid_gate_cat5 = 0xa;
constexpr int32_t k_mid_gate_cat6 = 0x14;
constexpr int32_t k_last_gate_cat4 = 2;
constexpr int32_t k_last_gate_cat5 = 2;
constexpr int32_t k_last_gate_cat6 = 3;

/// Factors applied when a gate opens.
constexpr int32_t k_scale_draw = 10;
constexpr int32_t k_scale_add = 5;
constexpr int32_t k_scale_five = 5;
constexpr int32_t k_scale_plus = 2;

/// Quotients of the rival limit, and of a doubled hand.
constexpr int32_t k_div10 = 10;
constexpr int32_t k_div5 = 5;
constexpr int32_t k_div3 = 3;

/// Mode that draws the wider quotas and divides the build count by 20.
constexpr int32_t k_mode_wide = 1;

/// Gather accepts a site when three times the inserted count is at most this.
constexpr int32_t k_gather_scale = 3;

/// Search mode passed while gathering, and the mode passed on the tick.
constexpr int32_t k_radius_tick = 0;
constexpr int32_t k_radius_gather = 2;

/// Spacing mode passed to the scaled spacing call.
constexpr int32_t k_spacing_mode = 1;

/// Site key used when the motion object has no site list.
constexpr int32_t k_any_site = -2;

/// Held unit. The unit record does not name this flag yet.
constexpr uint32_t k_unit_held = 0x1000u;

/// Ready to build. The unit record does not name this flag yet.
constexpr uint32_t k_unit_ready = 0x20u;

/// Quota draws. Mode 1 uses the wide bounds and adds 2 to category 4.
constexpr int32_t k_quota_narrow = 2;
constexpr int32_t k_quota_wide = 4;
constexpr int32_t k_quota_add = 1;
constexpr int32_t k_quota_add_wide = 2;

[[noreturn]] void end_named(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (fn == nullptr) {
        not_implemented(name);
    }
    return fn;
}

[[nodiscard]] BuilderState& state_of(BuilderSquad& self) {
    if (self.helper.squad == nullptr) {
        not_implemented("squad_slot");
    }
    return builder_state(self.helper);
}

[[nodiscard]] const BuilderState& state_of(const BuilderSquad& self) {
    if (self.helper.squad == nullptr) {
        not_implemented("squad_slot");
    }
    return builder_state(self.helper);
}

[[nodiscard]] SquadGroup& group_of(BuilderSquad& self) {
    if (self.helper.group == nullptr) {
        not_implemented("squad_slot");
    }
    return *self.helper.group;
}

[[nodiscard]] KingdomsPlayer& viewer_of(const BuilderState& state) {
    if (state.squad.player == nullptr) {
        not_implemented("squad_player");
    }
    return *state.squad.player;
}

/// A group slot that holds a builder. The helper is the builder's first field.
[[nodiscard]] BuilderSquad& builder_at(const SquadGroup& group, int32_t slot) {
    if (slot < 0 || slot >= k_squad_slot_count || group.slots[slot] == nullptr) {
        not_implemented("squad_slot");
    }
    return *reinterpret_cast<BuilderSquad*>(group.slots[slot]);
}

[[nodiscard]] int32_t roster_count(const SquadRoster& roster) noexcept {
    if (roster.units == nullptr || roster.count <= 0) {
        return 0;
    }
    return roster.count;
}

[[nodiscard]] int32_t draw(uint32_t& state, int32_t bound) noexcept {
    return static_cast<int32_t>(
        oa::base::game_math::random_bounded(state, static_cast<uint32_t>(bound))
    );
}

[[nodiscard]] int32_t at_least_floor(int32_t value) noexcept {
    return value >= k_draw_floor ? value : k_draw_floor;
}

/// Two's-complement negation. The most negative value stays itself.
[[nodiscard]] int32_t negate_wrap(int32_t value) noexcept {
    return static_cast<int32_t>(0u - static_cast<uint32_t>(value));
}

/// Absolute value. The most negative value stays itself.
[[nodiscard]] int32_t absolute_keep(int32_t value) noexcept {
    const uint32_t bits = static_cast<uint32_t>(value);
    const uint32_t sign = value < 0 ? 0xffffffffu : 0u;
    return static_cast<int32_t>((bits ^ sign) - sign);
}

[[nodiscard]] int32_t wrap_mul(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) * static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t wrap_sub(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

/// High half of a signed square.
[[nodiscard]] int32_t high_square(int32_t value) noexcept {
    const int64_t wide = static_cast<int64_t>(value) * static_cast<int64_t>(value);
    return static_cast<int32_t>(static_cast<uint64_t>(wide) >> 32);
}

/// Sum of the high halves of the two squared axis deltas. A tie is not smaller.
[[nodiscard]] int32_t high_rank(int32_t ax, int32_t az, int32_t bx, int32_t bz) noexcept {
    const uint32_t sum = static_cast<uint32_t>(high_square(wrap_sub(ax, bx))) +
                         static_cast<uint32_t>(high_square(wrap_sub(az, bz)));
    return static_cast<int32_t>(sum);
}

[[nodiscard]] int32_t high_word(int32_t value) noexcept {
    return static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(value) >> 16));
}

[[nodiscard]] int32_t world_from_cell(int16_t cell) noexcept {
    const uint32_t shifted = static_cast<uint32_t>(static_cast<int32_t>(cell))
                             << static_cast<uint32_t>(k_cell_shift);
    return static_cast<int32_t>(shifted + k_cell_bias);
}

/// Truncated square root of the squared high-word deltas. A tie is not larger.
[[nodiscard]] int32_t truncated_distance(int32_t ax, int32_t az, int32_t bx, int32_t bz) noexcept {
    namespace gm = oa::base::game_math;
    const int32_t dx = high_word(ax) - high_word(bx);
    const int32_t dz = high_word(az) - high_word(bz);
    const gm::Extended x = gm::to_extended(dx);
    const gm::Extended z = gm::to_extended(dz);
    const gm::Extended sum = gm::add(
        gm::multiply(x, x, gm::Precision::bits_64),
        gm::multiply(z, z, gm::Precision::bits_64),
        gm::Precision::bits_64
    );
    return gm::truncate_low32(gm::to_double(gm::square_root(sum, gm::Precision::bits_64)));
}

/// Toward-zero quotient of the doubled hand. The doubling wraps.
[[nodiscard]] int32_t third_of_double(int32_t hand) noexcept {
    const int32_t doubled = static_cast<int32_t>(static_cast<uint32_t>(hand) * 2u);
    return doubled / k_div3;
}

[[nodiscard]] bool build_amount_clear(float value) noexcept {
    // Equal, or unordered: a value that is not a number passes with zero.
    return value == 0.f || std::isnan(value);
}

[[nodiscard]] bool health_ready(const KingdomsUnit& unit, uint32_t max_damage) noexcept {
    const uint32_t gate = (max_damage * k_health_num) >> k_health_shift;
    const uint32_t health = static_cast<uint32_t>(static_cast<int32_t>(unit.health));
    return health >= gate;
}

[[nodiscard]] const KingdomsUnitDef&
definition_of(const KingdomsUnit& unit, const BuilderTickHooks& hooks) {
    const KingdomsUnitDef* definition =
        need(hooks.squad.unit_definition, "unit_definition")(hooks.squad.context, unit);
    if (definition == nullptr) {
        not_implemented("unit_definition");
    }
    return *definition;
}

[[nodiscard]] bool carrier_allows(const KingdomsUnit& unit, const BuilderTickHooks& hooks) {
    if (unit.carrier == 0) {
        return true;
    }
    const KingdomsUnit* carrier =
        need(hooks.squad.unit_carrier, "unit_carrier")(hooks.squad.context, unit);
    return carrier != nullptr && (carrier->flags & OA_KINGDOMS_UNIT_AIRBASE) != 0;
}

[[nodiscard]] bool tick_keeps(const KingdomsUnit& unit, const BuilderTickHooks& hooks) {
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (unit.flags & k_unit_held) != 0 ||
        (unit.flags & k_unit_ready) == 0) {
        return false;
    }
    if (!build_amount_clear(unit.build_remaining) || unit.occupy_follow != 0) {
        return false;
    }
    return carrier_allows(unit, hooks);
}

[[nodiscard]] int32_t site_count(const BuildSiteSpan& span) noexcept {
    if (span.begin == nullptr) {
        return 0;
    }
    return static_cast<int32_t>(span.end - span.begin);
}

[[nodiscard]] int32_t pointer_count(const void* const* begin, const void* const* end) noexcept {
    if (begin == nullptr) {
        return 0;
    }
    return static_cast<int32_t>(end - begin);
}

[[nodiscard]] int32_t cell_dword(const BuildSite& site) noexcept {
    int32_t packed = 0;
    std::memcpy(&packed, site.cell, sizeof packed);
    return packed;
}

[[nodiscard]] bool site_in_table(const BuildSiteSpan& span, int32_t index) noexcept {
    if (index < 0 || span.begin == nullptr) {
        return false;
    }
    const int32_t count = site_count(span);
    return static_cast<uint32_t>(index) < static_cast<uint32_t>(count);
}

void append_unit(KingdomsUnit** list, int32_t& count, KingdomsUnit* unit) {
    if (count >= k_builder_unit_limit) {
        end_named("builder_units");
    }
    list[count] = unit;
    ++count;
}

void remove_at(KingdomsUnit** list, int32_t& count, int32_t index) noexcept {
    for (int32_t cursor = index + 1; cursor < count; ++cursor) {
        list[cursor - 1] = list[cursor];
    }
    --count;
}

[[nodiscard]] int32_t rival_limit(const BuilderState& state, const KingdomsGame& game) {
    const KingdomsPlayer& viewer = viewer_of(state);
    int32_t ceiling = k_limit_floor;
    for (int32_t seat = 0; seat < k_seat_count; ++seat) {
        const KingdomsPlayer& player = game.players[seat];
        if (player.occupied == 0) {
            continue;
        }
        const uint8_t status = player.status;
        if (status != 1 && status != 2 && status != 3) {
            continue;
        }
        if (player.index == k_skipped_seat_index) {
            continue;
        }
        if (player.index > k_skipped_seat_index) {
            not_implemented("player_allied");
        }
        if (viewer.allied[player.index] != 0) {
            continue;
        }
        const int32_t limit = static_cast<int32_t>(player.unit_limit);
        if (limit > ceiling) {
            ceiling = limit;
        }
    }
    return ceiling;
}

/// Shared tail of a budget roll: scale, clamp, then maybe negate.
void finish_budget(
    int32_t& budget, uint32_t& random_state, int32_t wide_gate, int32_t mid_gate, int32_t last_gate
) {
    const int32_t wide = draw(random_state, wide_gate);
    if (wide == 0) {
        budget = wrap_mul(budget, draw(random_state, k_scale_draw) + k_scale_add);
    } else {
        const int32_t mid = draw(random_state, mid_gate);
        if (mid == 0) {
            budget = wrap_mul(budget, k_scale_five);
        } else {
            const int32_t last = draw(random_state, last_gate);
            if (last == 0) {
                budget = wrap_mul(budget, draw(random_state, k_draw_floor) + k_scale_plus);
            }
        }
    }
    if (budget > k_budget_cap) {
        budget = draw(random_state, k_scale_draw) + k_budget_base;
    }
    if (draw(random_state, k_draw_floor) == 0) {
        budget = negate_wrap(budget);
    }
}

void raise_quota(int32_t& quota, uint32_t& random_state) {
    const int32_t half = quota / k_draw_floor;
    const uint32_t added = static_cast<uint32_t>(draw(random_state, half) + k_quota_add);
    quota = static_cast<int32_t>(static_cast<uint32_t>(quota) + added);
}

[[nodiscard]] uint8_t
anchor_of(SquadHelper& squad, int32_t position[3], const BuilderTickHooks& hooks) {
    return need(hooks.squad_anchor, "squad_anchor")(hooks.squad.context, squad, position);
}

[[nodiscard]] const MotionSiteLists*
lists_of(const KingdomsUnit& unit, const BuilderTickHooks& hooks) {
    if (unit.motion == 0) {
        not_implemented("unit_motion");
    }
    return need(hooks.motion_site_lists, "motion_site_lists")(hooks.squad.context, unit);
}

[[nodiscard]] const void* indexed_site(const void* const* begin, int32_t site_id) {
    if (begin == nullptr) {
        not_implemented("motion_site_lists");
    }
    if (site_id < 0) {
        return begin[-site_id - 1];
    }
    return begin[site_id - 1];
}

struct UnitStore {
    KingdomsUnit* units[k_builder_unit_limit]{};
    int32_t count = 0;
};

void collect_ready(
    UnitStore& store,
    const SquadRoster& roster,
    int32_t category,
    bool gather_gates,
    const BuilderTickHooks& hooks
) {
    for (int32_t index = 0; index < roster_count(roster); ++index) {
        KingdomsUnit* unit = roster.units[index];
        if (unit == nullptr) {
            not_implemented("squad_slot");
        }
        if (gather_gates && !tick_keeps(*unit, hooks)) {
            continue;
        }
        const KingdomsUnitDef& definition = definition_of(*unit, hooks);
        if (!health_ready(*unit, definition.max_damage)) {
            continue;
        }
        if (!sim_unit_matches_build_class(unit, category, hooks.squad)) {
            continue;
        }
        append_unit(store.units, store.count, unit);
    }
}

[[nodiscard]] int32_t nearest_under(
    BuilderSquad& self,
    int32_t category,
    int32_t BuilderState::* quota,
    const BuilderTickHooks& hooks
) {
    int32_t own[3] = {};
    if (anchor_of(self.helper, own, hooks) == 0) {
        return 0;
    }
    const SquadGroup& group = group_of(self);
    int32_t best = 0;
    int32_t best_rank = 0;
    for (int32_t slot = 1; slot <= k_slot_last; ++slot) {
        SquadHelper* other = group.slots[slot];
        if (other == nullptr) {
            not_implemented("squad_slot");
        }
        if (other == &self.helper || other->squad == nullptr) {
            if (other->squad == nullptr && other != &self.helper) {
                not_implemented("squad_slot");
            }
            continue;
        }
        const BuilderState& state = builder_state(*other);
        if (roster_count(state.squad.units) == 0) {
            continue;
        }
        const int32_t count = sim_count_ready_builders(*other, category, hooks.squad);
        if (count >= state.*quota) {
            continue;
        }
        int32_t position[3] = {};
        if (anchor_of(*other, position, hooks) == 0) {
            continue;
        }
        const int32_t rank = high_rank(position[0], position[2], own[0], own[2]);
        if (best == 0 || rank < best_rank) {
            best = slot;
            best_rank = rank;
        }
    }
    return best;
}

} // namespace

int32_t sim_nearest_squad_slot(
    const SquadGroup& group, const int32_t point[3], int32_t minimum, const BuilderTickHooks& hooks
) {
    int32_t best = 0;
    int32_t best_rank = 0;
    for (int32_t slot = 1; slot <= k_slot_last; ++slot) {
        SquadHelper* helper = group.slots[slot];
        if (helper == nullptr || helper->squad == nullptr) {
            not_implemented("squad_slot");
        }
        if (roster_count(helper->squad->units) == 0) {
            continue;
        }
        if (minimum > 0) {
            const int32_t sum = sim_sum_squad_weapon_field(*helper, 0, hooks.squad);
            if (sum < minimum) {
                continue;
            }
        }
        int32_t position[3] = {};
        if (anchor_of(*helper, position, hooks) == 0) {
            continue;
        }
        const int32_t rank = high_rank(position[0], position[2], point[0], point[2]);
        if (best == 0 || rank < best_rank) {
            best = slot;
            best_rank = rank;
        }
    }
    return best;
}

int32_t sim_nearest_under_quota_cat2(BuilderSquad& self, const BuilderTickHooks& hooks) {
    return nearest_under(self, 2, &BuilderState::quota_cat2, hooks);
}

int32_t sim_nearest_under_quota_cat4(BuilderSquad& self, const BuilderTickHooks& hooks) {
    return nearest_under(self, 4, &BuilderState::quota_cat4, hooks);
}

int32_t sim_nearest_under_quota_cat5(BuilderSquad& self, const BuilderTickHooks& hooks) {
    return nearest_under(self, 5, &BuilderState::quota_cat5, hooks);
}

void sim_roll_cat4_budget(BuilderSquad& self, KingdomsGame& game, uint32_t& random_state) {
    BuilderState& state = state_of(self);
    const int32_t ceiling = rival_limit(state, game);
    int32_t budget = draw(random_state, at_least_floor(state.quota_cat4)) + k_quota_add;
    if (draw(random_state, k_add_gate) != 0) {
        const int32_t tenth = ceiling / k_div10;
        budget = static_cast<int32_t>(
            static_cast<uint32_t>(budget) +
            static_cast<uint32_t>(draw(random_state, at_least_floor(tenth)))
        );
        if (draw(random_state, k_add_gate_second) != 0) {
            const int32_t fifth = ceiling / k_div5;
            budget = static_cast<int32_t>(
                static_cast<uint32_t>(budget) +
                static_cast<uint32_t>(draw(random_state, at_least_floor(fifth)))
            );
        }
    }
    finish_budget(budget, random_state, k_wide_gate_cat4, k_mid_gate_cat4, k_last_gate_cat4);
    state.budget_cat4 = budget;
}

void sim_roll_cat5_budget(BuilderSquad& self, uint32_t& random_state) {
    BuilderState& state = state_of(self);
    int32_t budget = draw(random_state, at_least_floor(state.quota_cat5)) + k_quota_add;
    if (draw(random_state, k_add_gate) != 0) {
        budget = static_cast<int32_t>(
            static_cast<uint32_t>(budget) +
            static_cast<uint32_t>(draw(random_state, at_least_floor(state.quota_cat5)))
        );
    }
    finish_budget(budget, random_state, k_wide_gate_later, k_mid_gate_cat5, k_last_gate_cat5);
    state.budget_cat5 = budget;
}

void sim_roll_cat6_budget(BuilderSquad& self, uint32_t& random_state) {
    BuilderState& state = state_of(self);
    int32_t budget = draw(random_state, at_least_floor(state.quota_cat6)) + k_quota_add;
    if (draw(random_state, k_add_gate) != 0) {
        budget = static_cast<int32_t>(
            static_cast<uint32_t>(budget) +
            static_cast<uint32_t>(draw(random_state, at_least_floor(state.quota_cat6)))
        );
    }
    finish_budget(budget, random_state, k_wide_gate_later, k_mid_gate_cat6, k_last_gate_cat6);
    state.budget_cat6 = budget;
}

void sim_roll_squad_budgets(BuilderSquad& self, KingdomsGame& game, uint32_t& random_state) {
    sim_roll_cat4_budget(self, game, random_state);
    sim_roll_cat5_budget(self, random_state);
    sim_roll_cat6_budget(self, random_state);
}

BuilderSquad& sim_init_builder_squad(
    BuilderSquad& self,
    SquadGroup& group,
    BuilderState& state,
    KingdomsGame& game,
    uint32_t& random_state
) {
    sim_init_squad_helper(self.helper, group, state.squad);
    // The helper initialiser clears a different field. This builder's wake starts at 0.
    self.next_wake = 0;
    if (state.mode == k_mode_wide) {
        state.quota_cat2 = draw(random_state, k_quota_narrow) + k_quota_add;
        state.quota_cat4 = draw(random_state, k_quota_wide) + k_quota_add_wide;
        state.quota_cat5 = draw(random_state, k_quota_wide);
        state.quota_cat6 = draw(random_state, k_quota_wide);
    } else {
        state.quota_cat2 = draw(random_state, k_quota_narrow) + k_quota_add;
        state.quota_cat4 = draw(random_state, k_quota_narrow) + k_quota_add;
        state.quota_cat5 = draw(random_state, k_quota_narrow);
        state.quota_cat6 = draw(random_state, k_quota_narrow);
    }
    sim_roll_squad_budgets(self, game, random_state);
    return self;
}

uint8_t
sim_claim_build_site(BuilderSquad& self, const BuildSiteSpan& sites, int32_t index) noexcept {
    if (!site_in_table(sites, index) || sites.begin[index].live == 0) {
        return 0;
    }
    state_of(self).site_id = index + 1;
    return 1;
}

uint8_t
sim_claim_alt_build_site(BuilderSquad& self, const BuildSiteSpan& sites, int32_t index) noexcept {
    if (!site_in_table(sites, index) || sites.begin[index].live == 0) {
        return 0;
    }
    state_of(self).site_id = -1 - index;
    return 1;
}

uint8_t sim_load_build_site(
    const BuilderSquad& self, const BuildSiteTables& sites, int32_t* out_cell
) noexcept {
    const int32_t site_id = state_of(self).site_id;
    if (site_id == 0) {
        return 0;
    }
    uint32_t index_bits = static_cast<uint32_t>(site_id);
    bool alternate = false;
    if (site_id < 0) {
        alternate = true;
        index_bits = 0u - index_bits;
    }
    index_bits -= 1u;
    const int32_t index = static_cast<int32_t>(index_bits);
    if (index < 0) {
        return 0;
    }
    const BuildSiteSpan& table = alternate ? sites.alternate : sites.primary;
    if (!site_in_table(table, index) || table.begin[index].live == 0) {
        return 0;
    }
    *out_cell = cell_dword(table.begin[index]);
    return 1;
}

uint8_t sim_squad_anchor_position(
    BuilderSquad& self,
    int32_t position[3],
    const BuildSiteTables& sites,
    const BuilderSquadHooks& hooks
) {
    int32_t cell = 0;
    if (sim_load_build_site(self, sites, &cell) == 0) {
        return sim_average_squad_position(self.helper, position, 0, hooks) ? 1 : 0;
    }
    const uint32_t packed = static_cast<uint32_t>(cell);
    position[0] = world_from_cell(static_cast<int16_t>(packed));
    position[2] = world_from_cell(static_cast<int16_t>(packed >> 16));
    return 1;
}

void sim_take_squad_units(
    BuilderSquad& self,
    int32_t slot,
    int32_t count,
    int32_t category,
    uint8_t flag,
    uint32_t& random_state,
    const BuilderTickHooks& hooks
) {
    UnitStore store{};
    collect_ready(store, state_of(self).squad.units, category, false, hooks);
    while (store.count > 0 && count > 0) {
        const int32_t picked = draw(random_state, store.count);
        KingdomsUnit* unit = store.units[picked];
        remove_at(store.units, store.count, picked);
        if (flag != 0) {
            need(hooks.drop_order_pieces, "drop_order_pieces")(hooks.squad.context, *unit, 0);
        }
        need(hooks.squad.assign_squad, "assign_squad")(hooks.squad.context, *unit, slot);
        --count;
    }
}

void sim_stage_squad_units(
    BuilderSquad& self,
    int32_t slot,
    int32_t count,
    int32_t category,
    uint8_t flag,
    uint32_t& random_state,
    const BuildSiteTables& sites,
    const BuilderTickHooks& hooks
) {
    int32_t* own_slot =
        need(hooks.order_dword_slot, "order_dword_slot")(hooks.squad.context, self.helper, 0);
    if (own_slot == nullptr) {
        not_implemented("order_dword_slot");
    }
    if (*own_slot == 0) {
        return;
    }
    BuilderSquad& destination = builder_at(group_of(self), slot);
    int32_t* other_slot = need(hooks.order_dword_slot, "order_dword_slot")(
        hooks.squad.context, destination.helper, 0
    );
    if (other_slot == nullptr) {
        not_implemented("order_dword_slot");
    }
    const int32_t other_id = *other_slot;
    if (other_id == 0) {
        return;
    }
    UnitStore store{};
    collect_ready(store, state_of(self).squad.units, category, false, hooks);
    while (store.count > 0 && count > 0) {
        const int32_t picked = draw(random_state, store.count);
        KingdomsUnit* unit = store.units[picked];
        remove_at(store.units, store.count, picked);
        const MotionSiteLists* lists = lists_of(*unit, hooks);
        if (lists != nullptr) {
            const int32_t alt_list = pointer_count(lists->alternate_begin, lists->alternate_end);
            if (alt_list != site_count(sites.alternate)) {
                return;
            }
            const int32_t primary_list = pointer_count(lists->primary_begin, lists->primary_end);
            if (primary_list != site_count(sites.primary)) {
                return;
            }
            const int32_t own_id = state_of(self).site_id;
            const void* own_site =
                indexed_site(own_id < 0 ? lists->alternate_begin : lists->primary_begin, own_id);
            const void* other_site = indexed_site(
                other_id < 0 ? lists->alternate_begin : lists->primary_begin, other_id
            );
            if (own_site != other_site) {
                --count;
                continue;
            }
        }
        if (flag != 0) {
            need(hooks.drop_order_pieces, "drop_order_pieces")(hooks.squad.context, *unit, 0);
        }
        need(hooks.squad.assign_squad, "assign_squad")(hooks.squad.context, *unit, slot);
        --count;
    }
}

uint8_t sim_gather_build_candidates(
    BuilderSquad& self,
    int32_t slot,
    int32_t threshold,
    uint32_t& random_state,
    const BuildSiteTables& sites,
    const BuilderTickHooks& hooks
) {
    BuilderState& state = state_of(self);
    UnitStore store{};
    collect_ready(store, state.squad.units, 3, true, hooks);
    if (store.count == 0) {
        collect_ready(store, state.squad.units, 2, true, hooks);
    }
    if (store.count == 0) {
        return 0;
    }
    KingdomsUnit* unit = store.units[draw(random_state, store.count)];
    const MotionSiteLists* lists = lists_of(*unit, hooks);
    bool any_site = false;
    const void* site_key = nullptr;
    if (lists == nullptr) {
        any_site = true;
    } else {
        if (state.site_id == 0) {
            return 0;
        }
        const int32_t alt_list = pointer_count(lists->alternate_begin, lists->alternate_end);
        if (alt_list != site_count(sites.alternate)) {
            return 0;
        }
        const int32_t primary_list = pointer_count(lists->primary_begin, lists->primary_end);
        if (primary_list != site_count(sites.primary)) {
            return 0;
        }
        site_key = indexed_site(
            state.site_id < 0 ? lists->alternate_begin : lists->primary_begin, state.site_id
        );
    }
    int32_t anchor[3] = {};
    if (anchor_of(self.helper, anchor, hooks) == 0) {
        return 0;
    }
    const BuildSiteSpan& table = sites.alternate;
    const int32_t count = site_count(table);
    int32_t best_index = -1;
    int32_t best_distance = 0;
    int32_t best_position[3] = {};
    if (table.begin != nullptr) {
        for (int32_t index = 0; static_cast<uint32_t>(index) < static_cast<uint32_t>(count);
             ++index) {
            const int32_t claim_id = -1 - index;
            const BuildSite& site = table.begin[index];
            if (site.live == 0) {
                continue;
            }
            if (!any_site) {
                if (lists == nullptr || lists->alternate_begin == nullptr) {
                    not_implemented("motion_site_lists");
                }
                if (site_key != lists->alternate_begin[index]) {
                    continue;
                }
            }
            const int32_t packed = cell_dword(site);
            const int32_t world_x = world_from_cell(static_cast<int16_t>(packed));
            const int32_t world_z =
                world_from_cell(static_cast<int16_t>(static_cast<uint32_t>(packed) >> 16));
            const int32_t distance = truncated_distance(anchor[0], anchor[2], world_x, world_z);
            if (best_index >= 0 && distance > best_distance) {
                continue;
            }
            bool rejected = false;
            const SquadGroup& group = group_of(self);
            for (int32_t other_slot = 1; other_slot <= k_slot_last; ++other_slot) {
                SquadHelper* other = group.slots[other_slot];
                if (other == nullptr || other->squad == nullptr) {
                    not_implemented("squad_slot");
                }
                const BuilderState& other_state = builder_state(*other);
                if (roster_count(other_state.squad.units) != 0 && other_state.site_id == claim_id) {
                    rejected = true;
                    break;
                }
                if (roster_count(other_state.squad.units) == 0) {
                    continue;
                }
                int32_t other_position[3] = {};
                if (anchor_of(*other, other_position, hooks) == 0) {
                    continue;
                }
                int32_t radius = 0;
                const uint8_t got = need(hooks.build_search_radius, "build_search_radius")(
                    hooks.squad.context, *other, k_radius_gather, &radius
                );
                if (got == 0) {
                    continue;
                }
                const int32_t apart =
                    truncated_distance(other_position[0], other_position[2], world_x, world_z);
                if (apart <= radius) {
                    rejected = true;
                    break;
                }
            }
            if (!rejected) {
                best_index = index;
                best_distance = distance;
                best_position[0] = world_x;
                best_position[1] = 0;
                best_position[2] = world_z;
            }
        }
    }
    if (best_index < 0) {
        return 0;
    }
    SortedInsert record{};
    record.mark = static_cast<uint8_t>(static_cast<uint32_t>(threshold) >> 24);
    const int32_t spacing = need(hooks.build_spacing_scaled, "build_spacing_scaled")(
        hooks.squad.context, k_spacing_mode
    );
    need(hooks.insert_sorted, "insert_sorted")(
        hooks.squad.context, unit->seat_byte, best_position, spacing, 0, record
    );
    int32_t accepted = 0;
    if (record.begin != nullptr) {
        accepted = static_cast<int32_t>(record.end - record.begin);
    }
    const uint32_t triple = static_cast<uint32_t>(accepted) * static_cast<uint32_t>(k_gather_scale);
    if (triple > static_cast<uint32_t>(threshold)) {
        return 0;
    }
    need(hooks.squad.assign_squad, "assign_squad")(hooks.squad.context, *unit, slot);
    BuilderSquad& destination = builder_at(group_of(self), slot);
    (void)sim_claim_alt_build_site(destination, sites.alternate, best_index);
    return 1;
}

void sim_tick_builder(
    BuilderSquad& self,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuildSiteTables& sites,
    const BuilderTickHooks& hooks
) {
    const uint32_t step = static_cast<uint32_t>(draw(random_state, k_wake_bound) + k_wake_margin);
    self.next_wake = static_cast<int32_t>(game.sim_tick + step);
    BuilderState& state = state_of(self);
    if (roster_count(state.squad.units) == 0) {
        state.site_id = 0;
        return;
    }
    if (state.site_id != 0) {
        int32_t ignored = 0;
        if (sim_load_build_site(self, sites, &ignored) == 0) {
            state.site_id = 0;
        }
    }
    int32_t position[3] = {};
    if (anchor_of(self.helper, position, hooks) == 0) {
        return;
    }
    int32_t radius = 0;
    const uint8_t have_radius = need(hooks.build_search_radius, "build_search_radius")(
        hooks.squad.context, self.helper, k_radius_tick, &radius
    );
    if (have_radius == 0) {
        return;
    }
    const uint8_t side = group_of(self).mark;
    const uint8_t inside = need(hooks.unit_inside_radius, "unit_inside_radius")(
        hooks.squad.context, side, position, radius
    );
    const int32_t units = roster_count(state.squad.units);
    for (int32_t index = 0; index < units; ++index) {
        KingdomsUnit* unit = state.squad.units.units[index];
        if (unit == nullptr) {
            not_implemented("squad_slot");
        }
        if (!tick_keeps(*unit, hooks)) {
            continue;
        }
        const KingdomsUnitDef& definition = definition_of(*unit, hooks);
        if (definition.build_list_a == 0) {
            if (unit->motion != 0) {
                need(hooks.seek_build_site, "seek_build_site")(
                    hooks.squad.context, self, *unit, inside
                );
            }
            continue;
        }
        if ((unit->flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0) {
            need(hooks.gate_building_build, "gate_building_build")(
                hooks.squad.context, self, *unit
            );
            continue;
        }
        const bool commander = (definition.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0;
        if (!commander && unit->node_list != 0) {
            const uint8_t first =
                need(hooks.named_record_mark, "named_record_mark")(hooks.squad.context, *unit);
            if (first == 1) {
                continue;
            }
            const uint8_t second =
                need(hooks.named_record_mark, "named_record_mark")(hooks.squad.context, *unit);
            if (second == 2) {
                continue;
            }
        }
        if (unit->motion != 0) {
            need(hooks.issue_building_build, "issue_building_build")(
                hooks.squad.context, self, *unit, inside
            );
        }
    }
    const KingdomsPlayer& viewer = viewer_of(state);
    const int32_t builds =
        need(hooks.player_build_count, "player_build_count")(hooks.squad.context, viewer.index);
    const int32_t divisor = state.mode == k_mode_wide ? k_divisor_wide : k_divisor_other;
    if (builds / divisor > state.quota_cat2) {
        raise_quota(state.quota_cat2, random_state);
        raise_quota(state.quota_cat4, random_state);
        raise_quota(state.quota_cat5, random_state);
        raise_quota(state.quota_cat6, random_state);
    }
    const int32_t ready_three = sim_count_ready_builders(self.helper, 3, hooks.squad);
    int32_t adjusted = ready_three - 1;
    if (state.mode == k_mode_wide) {
        ++adjusted;
    }
    const int32_t ready_two = sim_count_ready_builders(self.helper, 2, hooks.squad);
    const int32_t surplus = ready_two - state.quota_cat2;
    const int32_t ready_four = sim_count_ready_builders(self.helper, 4, hooks.squad);
    const int32_t hand4 = state.budget_cat4 < 0 ? ready_four - state.quota_cat4 : ready_four;
    const int32_t ready_five = sim_count_ready_builders(self.helper, 5, hooks.squad);
    const int32_t hand5 = state.budget_cat5 < 0 ? ready_five - state.quota_cat5 : ready_five;
    const int32_t ready_six = sim_count_ready_builders(self.helper, 6, hooks.squad);
    const int32_t hand6 = state.budget_cat6 < 0 ? ready_six - state.quota_cat6 : ready_six;
    const int32_t over_source = surplus > adjusted ? surplus : adjusted;
    const bool local_over = over_source > 0;
    bool flag4 = hand4 >= absolute_keep(state.budget_cat4);
    bool flag5 = hand5 >= absolute_keep(state.budget_cat5);
    const bool flag6 = hand6 >= absolute_keep(state.budget_cat6);

    bool staged = false;
    if (surplus > 0 && draw(random_state, k_draw_floor) == 0) {
        const int32_t found = sim_nearest_under_quota_cat2(self, hooks);
        if (found != 0) {
            sim_stage_squad_units(self, found, 1, 2, 0, random_state, sites, hooks);
            staged = true;
        }
    }
    if (!staged && local_over) {
        const int32_t empty = sim_find_empty_squad_slot(group_of(self));
        int32_t hand = 0;
        if (hand4 > 0) {
            hand = hand4;
        } else if (hand5 > 0) {
            hand = hand5;
        }
        if (empty != 0 &&
            sim_gather_build_candidates(self, empty, hand, random_state, sites, hooks) != 0) {
            if (hand4 > 0) {
                sim_take_squad_units(self, empty, hand4, 4, 1, random_state, hooks);
                if (flag4) {
                    sim_roll_cat4_budget(self, game, random_state);
                    flag4 = false;
                }
            }
            if (hand5 > 0) {
                sim_take_squad_units(self, empty, hand5, 5, 1, random_state, hooks);
                if (flag5) {
                    sim_roll_cat5_budget(self, random_state);
                    flag5 = false;
                }
            }
        }
    }
    if (hand4 > 0 && draw(random_state, k_scale_draw) == 0) {
        const int32_t found = sim_nearest_under_quota_cat4(self, hooks);
        if (found != 0) {
            sim_stage_squad_units(self, found, 1, 4, 0, random_state, sites, hooks);
            flag4 = false;
            sim_roll_cat4_budget(self, game, random_state);
        }
    }
    if (hand5 > 0 && draw(random_state, k_scale_draw) == 0) {
        const int32_t found = sim_nearest_under_quota_cat5(self, hooks);
        if (found != 0) {
            sim_stage_squad_units(self, found, 1, 5, 0, random_state, sites, hooks);
            flag5 = false;
            sim_roll_cat5_budget(self, random_state);
        }
    }
    if (flag4 || flag5) {
        const int32_t opened =
            need(hooks.open_builder_slot, "open_builder_slot")(hooks.squad.context, group_of(self));
        if (opened != 0) {
            BuilderState& dest = state_of(builder_at(group_of(self), opened));
            dest.quota_cat5 = 0;
            dest.quota_cat4 = 0;
            int32_t use_slot = opened;
            if (flag4) {
                sim_take_squad_units(self, use_slot + 1, hand4, 4, 1, random_state, hooks);
                dest.quota_cat5 += hand4;
                dest.quota_cat4 += draw(random_state, third_of_double(hand4));
                sim_roll_cat4_budget(self, game, random_state);
                use_slot = opened;
            }
            if (hand5 > 0) {
                const bool replace = flag5 && draw(random_state, k_add_gate_second) != 0;
                if (replace) {
                    const int32_t order_slot =
                        need(hooks.find_empty_order_slot, "find_empty_order_slot")(
                            hooks.squad.context, group_of(self)
                        );
                    sim_take_squad_units(self, order_slot, hand5, 5, 1, random_state, hooks);
                    dest.quota_cat5 = hand5;
                    dest.quota_cat4 = draw(random_state, third_of_double(hand5));
                } else {
                    sim_take_squad_units(self, use_slot + 1, hand5, 5, 1, random_state, hooks);
                    dest.quota_cat5 += hand5;
                    dest.quota_cat4 += draw(random_state, third_of_double(hand5));
                }
                if (flag5) {
                    sim_roll_cat5_budget(self, random_state);
                }
            }
        }
    }
    if (flag6) {
        const int32_t high = need(hooks.find_empty_high_slot, "find_empty_high_slot")(
            hooks.squad.context, group_of(self)
        );
        if (high != 0) {
            BuilderState& dest = state_of(builder_at(group_of(self), high));
            sim_take_squad_units(self, high + 1, hand6, 6, 1, random_state, hooks);
            dest.quota_cat5 = hand6;
            dest.quota_cat4 = draw(random_state, third_of_double(hand6));
            sim_roll_cat6_budget(self, random_state);
        }
    }
}

} // namespace oa::kingdoms::sim::orders
