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
constexpr int32_t k_rival_seat_count = 10;

/// A seat whose index byte equals this is not a rival.
constexpr uint8_t k_skipped_seat_index = 10;

/// Floor of the rival unit limit before any seat raises it.
constexpr int32_t k_limit_floor = 10;

/// Wake draw, then the margin added before the simulation tick.
constexpr int32_t k_wake_bound = 0x1e;
constexpr int32_t k_wake_margin = 0xf;

/// Divisor of the seat's build count. Squad 1 uses the smaller one.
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

/// Squad that draws the wider quotas and divides the build count by 20.
constexpr int32_t k_wide_squad = 1;

/// Gather accepts a site when three times the inserted count is at most this.
constexpr int32_t k_gather_scale = 3;

/// Search mode passed while gathering, and the mode passed on the tick.
constexpr int32_t k_radius_tick = 0;
constexpr int32_t k_radius_gather = 2;

/// Spacing mode passed to the scaled spacing call.
constexpr int32_t k_spacing_mode = 1;

/// Held unit. The unit record does not name this flag yet.
constexpr uint32_t k_unit_held = 0x1000u;

/// Ready to build. The unit record does not name this flag yet.
constexpr uint32_t k_unit_ready = 0x20u;

/// Quota draws. Squad 1 uses the wide bounds and adds 2 to category 4.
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

constexpr int32_t site_word = builder_value_site;
constexpr int32_t quota_cat2 = builder_value_quota_first;
constexpr int32_t quota_cat4 = quota_cat2 + 1;
constexpr int32_t quota_cat5 = quota_cat2 + 2;
constexpr int32_t quota_cat6 = quota_cat2 + 3;
constexpr int32_t budget_cat4 = builder_value_budget_first;
constexpr int32_t budget_cat5 = budget_cat4 + 1;
constexpr int32_t budget_cat6 = budget_cat4 + 2;

static_assert(offsetof(SquadState, values) + site_word * 4 == 0xc);
static_assert(offsetof(SquadState, values) + quota_cat2 * 4 == 0x10);
static_assert(offsetof(SquadState, values) + quota_cat4 * 4 == 0x14);
static_assert(offsetof(SquadState, values) + quota_cat5 * 4 == 0x18);
static_assert(offsetof(SquadState, values) + quota_cat6 * 4 == 0x1c);
static_assert(offsetof(SquadState, values) + budget_cat4 * 4 == 0x20);
static_assert(offsetof(SquadState, values) + budget_cat5 * 4 == 0x24);
static_assert(offsetof(SquadState, values) + budget_cat6 * 4 == 0x28);

[[noreturn]] void invalid(const char* name) {
    std::fprintf(stderr, "invalid builder %s\n", name);
    std::abort();
}

template <typename T>
T& checked(T* value, const char* name) {
    if (!value)
        invalid(name);
    return *value;
}

SquadState& state_of(const BuildSquad& self, const BuilderTickHooks& hooks) {
    const auto& links = hooks.build.links;
    return checked(need(links.state_at, "state_at")(links.context, self.state), "squad state");
}

BuildSquadTable& group_of(const BuildSquad& self, const BuilderTickHooks& hooks) {
    const auto& links = hooks.build.links;
    return checked(need(links.table_at, "table_at")(links.context, self.table), "squad table");
}

const KingdomsPlayer& viewer_of(const BuildSquad& self, const BuilderTickHooks& hooks) {
    const auto& links = hooks.build.links;
    return checked(
        need(links.seat_at, "seat_at")(links.context, group_of(self, hooks).seat), "table seat"
    );
}

BuildSquad& builder_at(const BuildSquadTable& group, int32_t slot, const BuilderTickHooks& hooks) {
    if (slot < 0 || slot >= squad_table_slot_count)
        invalid("slot index");
    const auto& links = hooks.build.links;
    return checked(
        need(links.squad_at, "squad_at")(links.context, group.squads[slot]), "squad link"
    );
}

KingdomsUnit* roster_unit(const SquadState& state, int32_t index, const BuilderTickHooks& hooks) {
    const auto& links = hooks.build.links;
    const oa_ref32 position =
        state.units_begin + static_cast<uint32_t>(index) * squad_list_entry_bytes;
    const oa_ref32 entry = need(links.list_entry, "list_entry")(links.context, position);
    return &checked(need(links.unit_at, "unit_at")(links.context, entry), "roster unit");
}

// The class, weapon and average queries take a resolved roster for the duration
// of the call. Only the unit links are needed, never a second set of quotas.
template <typename Query>
auto query_roster(const SquadState& state, const BuilderTickHooks& hooks, Query query) {
    KingdomsUnit* units[k_builder_unit_limit];
    const int32_t count = squad_list_count(state);
    if (count > k_builder_unit_limit)
        end_named("builder_units");
    for (int32_t index = 0; index < count; ++index) {
        units[index] = roster_unit(state, index, hooks);
    }
    Squad squad{};
    squad.units = {units, count, k_builder_unit_limit};
    SquadHelper helper{};
    helper.squad = &squad;
    return query(helper);
}

int32_t ready_count(const SquadState& state, int32_t category, const BuilderTickHooks& hooks) {
    return query_roster(state, hooks, [&](const SquadHelper& helper) {
        return sim_count_ready_builders(helper, category, hooks.squad);
    });
}

// The two empty-slot searches use only roster presence. Resolve the first
// entry of each occupied list, leaving empty lists null.
template <int32_t First, int32_t Last>
int32_t empty_slot(const BuildSquadTable& table, const BuilderTickHooks& hooks) {
    constexpr int32_t size = Last - First + 1;
    Squad squads[size]{};
    KingdomsUnit* first[size]{};
    SquadGroup group{};
    SquadHelper helpers[size]{};
    OrderRoster roster{};
    for (int32_t slot = First; slot <= Last; ++slot) {
        const auto& state = state_of(builder_at(table, slot, hooks), hooks);
        const int32_t index = slot - First;
        if constexpr (Last == k_high_slot_last) {
            roster.slots[slot] = &squads[index];
        } else {
            helpers[index].squad = &squads[index];
            group.slots[slot] = &helpers[index];
        }
        if (squad_list_empty(state))
            break;
        first[index] = roster_unit(state, 0, hooks);
        squads[index].units = {&first[index], 1, 1};
    }
    if constexpr (Last == k_high_slot_last)
        return sim_first_empty_high_slot(roster);
    else
        return sim_find_empty_squad_slot(group);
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
    return checked(definition, "unit definition");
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

int32_t raise_quota(int32_t quota, uint32_t& random_state) {
    const int32_t half = quota / k_draw_floor;
    const uint32_t added = static_cast<uint32_t>(draw(random_state, half) + k_quota_add);
    return static_cast<int32_t>(static_cast<uint32_t>(quota) + added);
}

uint8_t
anchor_of(const BuildSquad& squad, map::CellPoint& position, const BuilderTickHooks& hooks) {
    return need(hooks.build.squad_position, "squad_position")(hooks.build.context, squad, position);
}

uint8_t order_code(const KingdomsUnit& unit, const BuildSiteHooks& build) {
    const auto& order =
        checked(need(build.order_at, "order_at")(build.context, unit.node_list), "order link");
    return checked(need(build.order_kind, "order_kind")(build.context, order.kind), "order kind")
        .code;
}

[[nodiscard]] const MotionSiteLists*
lists_of(const KingdomsUnit& unit, const BuilderTickHooks& hooks) {
    if (unit.motion == 0) {
        invalid("unit motion");
    }
    return need(hooks.motion_site_lists, "motion_site_lists")(hooks.squad.context, unit);
}

oa_ref32 indexed_site(const MotionSiteLists& lists, int32_t site_id) {
    const bool alternate = site_id < 0;
    const auto entries = alternate ? lists.alternate : lists.primary;
    const uint32_t index =
        alternate ? ~static_cast<uint32_t>(site_id) : static_cast<uint32_t>(site_id) - 1u;
    if (index >= entries.size())
        invalid("motion site index");
    return entries[index];
}

struct UnitStore {
    KingdomsUnit* units[k_builder_unit_limit]{};
    int32_t count = 0;
};

void collect_ready(
    UnitStore& store,
    const SquadState& roster,
    int32_t category,
    bool gather_gates,
    const BuilderTickHooks& hooks
) {
    for (int32_t index = 0; index < squad_list_count(roster); ++index) {
        KingdomsUnit* unit = roster_unit(roster, index, hooks);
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

[[nodiscard]] int32_t
nearest_under(BuildSquad& self, int32_t category, int32_t quota, const BuilderTickHooks& hooks) {
    map::CellPoint own{};
    if (anchor_of(self, own, hooks) == 0) {
        return 0;
    }
    const BuildSquadTable& group = group_of(self, hooks);
    int32_t best = 0;
    int32_t best_rank = 0;
    for (int32_t slot = 1; slot <= k_slot_last; ++slot) {
        BuildSquad& other = builder_at(group, slot, hooks);
        if (&other == &self)
            continue;
        const SquadState& state = state_of(other, hooks);
        if (squad_list_empty(state))
            continue;
        const int32_t count = ready_count(state, category, hooks);
        if (count >= state.values[quota]) {
            continue;
        }
        map::CellPoint position{};
        if (anchor_of(other, position, hooks) == 0) {
            continue;
        }
        const int32_t rank = high_rank(position.x, position.z, own.x, own.z);
        if (best == 0 || rank < best_rank) {
            best = slot;
            best_rank = rank;
        }
    }
    return best;
}

} // namespace

int32_t builder_rival_limit(const KingdomsPlayer& viewer, const KingdomsGame& game) {
    int32_t ceiling = k_limit_floor;
    for (int32_t seat = 0; seat < k_rival_seat_count; ++seat) {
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
            invalid("alliance seat index");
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

int32_t sim_nearest_squad_slot(
    const BuildSquadTable& group,
    const int32_t point[3],
    int32_t minimum,
    const BuilderTickHooks& hooks
) {
    int32_t best = 0;
    int32_t best_rank = 0;
    for (int32_t slot = 1; slot <= k_slot_last; ++slot) {
        BuildSquad& helper = builder_at(group, slot, hooks);
        const auto& state = state_of(helper, hooks);
        if (squad_list_empty(state))
            continue;
        if (minimum > 0) {
            const int32_t sum = query_roster(state, hooks, [&](const SquadHelper& resolved) {
                return sim_sum_squad_weapon_field(resolved, 0, hooks.squad);
            });
            if (sum < minimum) {
                continue;
            }
        }
        map::CellPoint position{};
        if (anchor_of(helper, position, hooks) == 0) {
            continue;
        }
        const int32_t rank = high_rank(position.x, position.z, point[0], point[2]);
        if (best == 0 || rank < best_rank) {
            best = slot;
            best_rank = rank;
        }
    }
    return best;
}

int32_t sim_nearest_under_quota_cat2(BuildSquad& self, const BuilderTickHooks& hooks) {
    return nearest_under(self, 2, quota_cat2, hooks);
}

int32_t sim_nearest_under_quota_cat4(BuildSquad& self, const BuilderTickHooks& hooks) {
    return nearest_under(self, 4, quota_cat4, hooks);
}

int32_t sim_nearest_under_quota_cat5(BuildSquad& self, const BuilderTickHooks& hooks) {
    return nearest_under(self, 5, quota_cat5, hooks);
}

void sim_roll_cat4_budget(
    BuildSquad& self, KingdomsGame& game, uint32_t& random_state, const BuilderTickHooks& hooks
) {
    SquadState& state = state_of(self, hooks);
    const int32_t ceiling = builder_rival_limit(viewer_of(self, hooks), game);
    int32_t budget = draw(random_state, at_least_floor(state.values[quota_cat4])) + k_quota_add;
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
    state.values[budget_cat4] = budget;
}

void sim_roll_cat5_budget(SquadState& state, uint32_t& random_state) {
    int32_t budget = draw(random_state, at_least_floor(state.values[quota_cat5])) + k_quota_add;
    if (draw(random_state, k_add_gate) != 0) {
        budget = static_cast<int32_t>(
            static_cast<uint32_t>(budget) +
            static_cast<uint32_t>(draw(random_state, at_least_floor(state.values[quota_cat5])))
        );
    }
    finish_budget(budget, random_state, k_wide_gate_later, k_mid_gate_cat5, k_last_gate_cat5);
    state.values[budget_cat5] = budget;
}

void sim_roll_cat6_budget(SquadState& state, uint32_t& random_state) {
    int32_t budget = draw(random_state, at_least_floor(state.values[quota_cat6])) + k_quota_add;
    if (draw(random_state, k_add_gate) != 0) {
        budget = static_cast<int32_t>(
            static_cast<uint32_t>(budget) +
            static_cast<uint32_t>(draw(random_state, at_least_floor(state.values[quota_cat6])))
        );
    }
    finish_budget(budget, random_state, k_wide_gate_later, k_mid_gate_cat6, k_last_gate_cat6);
    state.values[budget_cat6] = budget;
}

void sim_roll_squad_budgets(
    BuildSquad& self, KingdomsGame& game, uint32_t& random_state, const BuilderTickHooks& hooks
) {
    sim_roll_cat4_budget(self, game, random_state, hooks);
    auto& state = state_of(self, hooks);
    sim_roll_cat5_budget(state, random_state);
    sim_roll_cat6_budget(state, random_state);
}

BuildSquad& sim_init_builder_squad(
    BuildSquad& self,
    oa_ref32 table,
    oa_ref32 state_ref,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuilderTickHooks& hooks
) {
    self.table = table;
    self.state = state_ref;
    self.wake_tick = 0;
    self.seat_index = group_of(self, hooks).seat_index;
    auto& state = state_of(self, hooks);
    if (state.number == k_wide_squad) {
        state.values[quota_cat2] = draw(random_state, k_quota_narrow) + k_quota_add;
        state.values[quota_cat4] = draw(random_state, k_quota_wide) + k_quota_add_wide;
        state.values[quota_cat5] = draw(random_state, k_quota_wide);
        state.values[quota_cat6] = draw(random_state, k_quota_wide);
    } else {
        state.values[quota_cat2] = draw(random_state, k_quota_narrow) + k_quota_add;
        state.values[quota_cat4] = draw(random_state, k_quota_narrow) + k_quota_add;
        state.values[quota_cat5] = draw(random_state, k_quota_narrow);
        state.values[quota_cat6] = draw(random_state, k_quota_narrow);
    }
    sim_roll_squad_budgets(self, game, random_state, hooks);
    return self;
}

uint8_t
sim_claim_build_site(SquadState& state, const BuildSiteSpan& sites, int32_t index) noexcept {
    if (!site_in_table(sites, index) || sites.begin[index].live == 0) {
        return 0;
    }
    state.values[site_word] = index + 1;
    return 1;
}

uint8_t
sim_claim_alt_build_site(SquadState& state, const BuildSiteSpan& sites, int32_t index) noexcept {
    if (!site_in_table(sites, index) || sites.begin[index].live == 0) {
        return 0;
    }
    state.values[site_word] = -1 - index;
    return 1;
}

uint8_t sim_load_build_site(
    const SquadState& state, const BuildSiteTables& sites, int32_t* out_cell
) noexcept {
    const int32_t site_id = state.values[site_word];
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
    BuildSquad& self,
    int32_t position[3],
    const BuildSiteTables& sites,
    const BuilderTickHooks& hooks
) {
    const auto& state = state_of(self, hooks);
    int32_t cell = 0;
    if (sim_load_build_site(state, sites, &cell) == 0) {
        return query_roster(state, hooks, [&](const SquadHelper& helper) {
            const bool averaged = sim_average_squad_position(helper, position, 0, hooks.squad);
            return static_cast<uint8_t>(averaged ? 1 : 0);
        });
    }
    const uint32_t packed = static_cast<uint32_t>(cell);
    position[0] = world_from_cell(static_cast<int16_t>(packed));
    position[2] = world_from_cell(static_cast<int16_t>(packed >> 16));
    return 1;
}

void sim_take_squad_units(
    BuildSquad& self,
    int32_t slot,
    int32_t count,
    int32_t category,
    uint8_t flag,
    uint32_t& random_state,
    const BuilderTickHooks& hooks
) {
    UnitStore store{};
    collect_ready(store, state_of(self, hooks), category, false, hooks);
    while (store.count > 0 && count > 0) {
        const int32_t picked = draw(random_state, store.count);
        KingdomsUnit* unit = store.units[picked];
        remove_at(store.units, store.count, picked);
        if (flag != 0) {
            sim_drop_order_pieces(*unit, 0, checked(hooks.build.pieces, "order piece environment"));
        }
        need(hooks.squad.assign_squad, "assign_squad")(hooks.squad.context, *unit, slot);
        --count;
    }
}

void sim_stage_squad_units(
    BuildSquad& self,
    int32_t slot,
    int32_t count,
    int32_t category,
    uint8_t flag,
    uint32_t& random_state,
    const BuildSiteTables& sites,
    const BuilderTickHooks& hooks
) {
    const auto& state = state_of(self, hooks);
    if (state.values[site_word] == 0) {
        return;
    }
    BuildSquad& destination = builder_at(group_of(self, hooks), slot, hooks);
    const int32_t other_id = state_of(destination, hooks).values[site_word];
    if (other_id == 0) {
        return;
    }
    UnitStore store{};
    collect_ready(store, state, category, false, hooks);
    while (store.count > 0 && count > 0) {
        const int32_t picked = draw(random_state, store.count);
        KingdomsUnit* unit = store.units[picked];
        remove_at(store.units, store.count, picked);
        const MotionSiteLists* lists = lists_of(*unit, hooks);
        if (lists != nullptr) {
            const int32_t alt_list = static_cast<int32_t>(lists->alternate.size());
            if (alt_list != site_count(sites.alternate)) {
                return;
            }
            const int32_t primary_list = static_cast<int32_t>(lists->primary.size());
            if (primary_list != site_count(sites.primary)) {
                return;
            }
            const int32_t own_id = state.values[site_word];
            const oa_ref32 own_site = indexed_site(*lists, own_id);
            const oa_ref32 other_site = indexed_site(*lists, other_id);
            if (own_site != other_site) {
                --count;
                continue;
            }
        }
        if (flag != 0) {
            sim_drop_order_pieces(*unit, 0, checked(hooks.build.pieces, "order piece environment"));
        }
        need(hooks.squad.assign_squad, "assign_squad")(hooks.squad.context, *unit, slot);
        --count;
    }
}

uint8_t sim_gather_build_candidates(
    BuildSquad& self,
    int32_t slot,
    int32_t threshold,
    uint32_t& random_state,
    const BuildSiteTables& sites,
    const BuilderTickHooks& hooks
) {
    SquadState& state = state_of(self, hooks);
    UnitStore store{};
    collect_ready(store, state, 3, true, hooks);
    if (store.count == 0) {
        collect_ready(store, state, 2, true, hooks);
    }
    if (store.count == 0) {
        return 0;
    }
    KingdomsUnit* unit = store.units[draw(random_state, store.count)];
    const MotionSiteLists* lists = lists_of(*unit, hooks);
    bool any_site = false;
    oa_ref32 site_key = 0;
    if (lists == nullptr) {
        any_site = true;
    } else {
        if (state.values[site_word] == 0) {
            return 0;
        }
        const int32_t alt_list = static_cast<int32_t>(lists->alternate.size());
        if (alt_list != site_count(sites.alternate)) {
            return 0;
        }
        const int32_t primary_list = static_cast<int32_t>(lists->primary.size());
        if (primary_list != site_count(sites.primary)) {
            return 0;
        }
        site_key = indexed_site(*lists, state.values[site_word]);
    }
    map::CellPoint anchor{};
    if (anchor_of(self, anchor, hooks) == 0) {
        return 0;
    }
    const BuildSiteSpan& table = sites.alternate;
    const int32_t count = site_count(table);
    int32_t best_index = -1;
    int32_t best_distance = 0;
    map::CellPoint best_position{};
    if (table.begin != nullptr) {
        for (int32_t index = 0; static_cast<uint32_t>(index) < static_cast<uint32_t>(count);
             ++index) {
            const int32_t claim_id = -1 - index;
            const BuildSite& site = table.begin[index];
            if (site.live == 0) {
                continue;
            }
            if (!any_site) {
                if (site_key != lists->alternate[index]) {
                    continue;
                }
            }
            const int32_t packed = cell_dword(site);
            const int32_t world_x = world_from_cell(static_cast<int16_t>(packed));
            const int32_t world_z =
                world_from_cell(static_cast<int16_t>(static_cast<uint32_t>(packed) >> 16));
            const int32_t distance = truncated_distance(anchor.x, anchor.z, world_x, world_z);
            if (best_index >= 0 && distance > best_distance) {
                continue;
            }
            bool rejected = false;
            const BuildSquadTable& group = group_of(self, hooks);
            for (int32_t other_slot = 1; other_slot <= k_slot_last; ++other_slot) {
                BuildSquad& other = builder_at(group, other_slot, hooks);
                const SquadState& other_state = state_of(other, hooks);
                if (squad_list_empty(other_state))
                    continue;
                if (other_state.values[site_word] == claim_id) {
                    rejected = true;
                    break;
                }
                map::CellPoint other_position{};
                if (anchor_of(other, other_position, hooks) == 0) {
                    continue;
                }
                int32_t radius = 0;
                const uint8_t got =
                    build_search_radius(other, k_radius_gather, radius, hooks.build);
                if (got == 0) {
                    continue;
                }
                const int32_t apart =
                    truncated_distance(other_position.x, other_position.z, world_x, world_z);
                if (apart <= radius) {
                    rejected = true;
                    break;
                }
            }
            if (!rejected) {
                best_index = index;
                best_distance = distance;
                best_position.x = world_x;
                best_position.y = 0;
                best_position.z = world_z;
            }
        }
    }
    if (best_index < 0) {
        return 0;
    }
    auto& record = checked(hooks.gather, "gather storage");
    record.mark = static_cast<uint8_t>(static_cast<uint32_t>(threshold) >> 24);
    record.accepted.count = 0;
    const int32_t spacing = build_spacing_scaled(k_spacing_mode);
    sim_insert_sorted(
        unit->seat_byte, best_position, spacing, 0, record.accepted, hooks.build.seat_pictures
    );
    const int32_t accepted = record.accepted.count;
    const uint32_t triple = static_cast<uint32_t>(accepted) * static_cast<uint32_t>(k_gather_scale);
    if (triple > static_cast<uint32_t>(threshold)) {
        return 0;
    }
    need(hooks.squad.assign_squad, "assign_squad")(hooks.squad.context, *unit, slot);
    BuildSquad& destination = builder_at(group_of(self, hooks), slot, hooks);
    // Assignment succeeds regardless of the claim result.
    (void)sim_claim_alt_build_site(state_of(destination, hooks), sites.alternate, best_index);
    return 1;
}

void sim_tick_builder(
    BuildSquad& self,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuildSiteTables& sites,
    const BuilderTickHooks& hooks
) {
    const uint32_t step = static_cast<uint32_t>(draw(random_state, k_wake_bound) + k_wake_margin);
    self.wake_tick = game.sim_tick + step;
    SquadState& state = state_of(self, hooks);
    if (squad_list_empty(state)) {
        state.values[site_word] = 0;
        return;
    }
    if (state.values[site_word] != 0) {
        int32_t ignored = 0;
        if (sim_load_build_site(state, sites, &ignored) == 0) {
            state.values[site_word] = 0;
        }
    }
    map::CellPoint position{};
    if (anchor_of(self, position, hooks) == 0) {
        return;
    }
    int32_t radius = 0;
    if (!build_search_radius(self, k_radius_tick, radius, hooks.build))
        return;
    auto& table = group_of(self, hooks);
    const uint8_t inside = static_cast<uint8_t>(
        any_unit_inside_radius(table.seat_index, position, radius, hooks.build.seat_pictures)
    );
    for (int32_t index = 0; index < squad_list_count(state); ++index) {
        KingdomsUnit* unit = roster_unit(state, index, hooks);
        if (!tick_keeps(*unit, hooks)) {
            continue;
        }
        const KingdomsUnitDef& definition = definition_of(*unit, hooks);
        if (definition.build_list_a == 0) {
            if (unit->motion != 0) {
                sim_seek_build_site(self, *unit, inside, game, random_state, hooks.build);
            }
            continue;
        }
        if ((unit->flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0) {
            sim_gate_building_build(self, *unit, game, random_state, hooks.build);
            continue;
        }
        const bool commander = (definition.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0;
        if (!commander && unit->node_list != 0) {
            const uint8_t first = order_code(*unit, hooks.build);
            if (first == 1) {
                continue;
            }
            const uint8_t second = order_code(*unit, hooks.build);
            if (second == 2) {
                continue;
            }
        }
        if (unit->motion != 0) {
            sim_issue_building_build(self, *unit, inside, game, random_state, hooks.build);
        }
    }
    const KingdomsPlayer& viewer = viewer_of(self, hooks);
    const int32_t builds = read_picture_build_dword(viewer.index, hooks.build.seat_pictures);
    const int32_t divisor = state.number == k_wide_squad ? k_divisor_wide : k_divisor_other;
    if (builds / divisor > state.values[quota_cat2]) {
        state.values[quota_cat2] = raise_quota(state.values[quota_cat2], random_state);
        state.values[quota_cat4] = raise_quota(state.values[quota_cat4], random_state);
        state.values[quota_cat5] = raise_quota(state.values[quota_cat5], random_state);
        state.values[quota_cat6] = raise_quota(state.values[quota_cat6], random_state);
    }
    const int32_t ready_three = ready_count(state, 3, hooks);
    const int32_t adjusted = state.number == k_wide_squad ? ready_three : wrap_sub(ready_three, 1);
    const int32_t ready_two = ready_count(state, 2, hooks);
    const int32_t surplus = wrap_sub(ready_two, state.values[quota_cat2]);
    const int32_t ready_four = ready_count(state, 4, hooks);
    const int32_t hand4 =
        state.values[budget_cat4] < 0 ? wrap_sub(ready_four, state.values[quota_cat4]) : ready_four;
    const int32_t ready_five = ready_count(state, 5, hooks);
    const int32_t hand5 =
        state.values[budget_cat5] < 0 ? wrap_sub(ready_five, state.values[quota_cat5]) : ready_five;
    const int32_t ready_six = ready_count(state, 6, hooks);
    const int32_t hand6 =
        state.values[budget_cat6] < 0 ? wrap_sub(ready_six, state.values[quota_cat6]) : ready_six;
    const int32_t over_source = surplus > adjusted ? surplus : adjusted;
    const bool local_over = over_source > 0;
    bool flag4 = hand4 >= absolute_keep(state.values[budget_cat4]);
    bool flag5 = hand5 >= absolute_keep(state.values[budget_cat5]);
    const bool flag6 = hand6 >= absolute_keep(state.values[budget_cat6]);

    bool staged = false;
    if (surplus > 0 && draw(random_state, k_draw_floor) == 0) {
        const int32_t found = sim_nearest_under_quota_cat2(self, hooks);
        if (found != 0) {
            sim_stage_squad_units(self, found, 1, 2, 0, random_state, sites, hooks);
            staged = true;
        }
    }
    if (!staged && local_over) {
        const int32_t empty = empty_slot<k_squad_slot_first, k_squad_slot_last>(table, hooks);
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
                    sim_roll_cat4_budget(self, game, random_state, hooks);
                    flag4 = false;
                }
            }
            if (hand5 > 0) {
                sim_take_squad_units(self, empty, hand5, 5, 1, random_state, hooks);
                if (flag5) {
                    sim_roll_cat5_budget(state, random_state);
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
            sim_roll_cat4_budget(self, game, random_state, hooks);
        }
    }
    if (hand5 > 0 && draw(random_state, k_scale_draw) == 0) {
        const int32_t found = sim_nearest_under_quota_cat5(self, hooks);
        if (found != 0) {
            sim_stage_squad_units(self, found, 1, 5, 0, random_state, sites, hooks);
            flag5 = false;
            sim_roll_cat5_budget(state, random_state);
        }
    }
    if (flag4 || flag5) {
        const int32_t opened = open_builder_slot(table, hooks.build);
        if (opened != 0) {
            SquadState& dest = state_of(builder_at(table, opened, hooks), hooks);
            dest.values[quota_cat5] = 0;
            dest.values[quota_cat4] = 0;
            int32_t use_slot = opened;
            if (flag4) {
                sim_take_squad_units(self, use_slot + 1, hand4, 4, 1, random_state, hooks);
                dest.values[quota_cat5] += hand4;
                dest.values[quota_cat4] += draw(random_state, third_of_double(hand4));
                sim_roll_cat4_budget(self, game, random_state, hooks);
                use_slot = opened;
            }
            if (hand5 > 0) {
                const bool replace = flag5 && draw(random_state, k_add_gate_second) != 0;
                if (replace) {
                    const int32_t order_slot =
                        empty_slot<k_high_slot_first, k_high_slot_last>(table, hooks);
                    sim_take_squad_units(self, order_slot, hand5, 5, 1, random_state, hooks);
                    dest.values[quota_cat5] = hand5;
                    dest.values[quota_cat4] = draw(random_state, third_of_double(hand5));
                } else {
                    sim_take_squad_units(self, use_slot + 1, hand5, 5, 1, random_state, hooks);
                    dest.values[quota_cat5] += hand5;
                    dest.values[quota_cat4] += draw(random_state, third_of_double(hand5));
                }
                if (flag5) {
                    sim_roll_cat5_budget(state, random_state);
                }
            }
        }
    }
    if (flag6) {
        const int32_t high = find_empty_high_squad_slot(table, hooks.build.links);
        if (high != 0) {
            SquadState& dest = state_of(builder_at(table, high, hooks), hooks);
            sim_take_squad_units(self, high + 1, hand6, 6, 1, random_state, hooks);
            dest.values[quota_cat5] = hand6;
            dest.values[quota_cat4] = draw(random_state, third_of_double(hand6));
            sim_roll_cat6_budget(state, random_state);
        }
    }
}

} // namespace oa::kingdoms::sim::orders
