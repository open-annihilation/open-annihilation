// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Issuing a building and seeking a site.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::orders {
namespace {

using map::CellPoint;

/// Busy order. The order record does not name this bit yet.
constexpr uint32_t k_order_busy = 0x8u;
/// Order aimed at a unit. The order record does not name this bit yet.
constexpr uint32_t k_order_aimed_unit = 0x200u;
/// Order aimed at a point. The order record does not name this bit yet.
constexpr uint32_t k_order_aimed_point = 0x400u;
/// Order the queue drops from its head before it queues another. The order
/// record does not name this bit yet.
constexpr uint32_t k_order_droppable = 0x2000u;
/// Unit the seek walks past. The unit record does not name this bit yet.
constexpr uint32_t k_unit_held = 0x1000u;
/// Second unit flag the seek walks past. The unit record does not name this bit yet.
constexpr uint32_t k_unit_passed = 0x2000u;
/// Activity the seek walks past. The unit record does not name this bit yet.
constexpr uint8_t k_activity_search = 0x4u;
/// Low two flag bits. A behavior query keeps a unit only when they equal 1.
constexpr uint32_t k_class_mask = 0x3u;
constexpr uint32_t k_class_mobile = 0x1u;

constexpr int32_t k_spacing_floor_scale = 5;
constexpr int32_t k_radius_shift = 4;
constexpr int32_t k_radius_fallback = 0x140;
constexpr int32_t k_radius_floor = 0xa0;
constexpr int32_t k_damage_shift = 2;
constexpr int32_t k_div5_magic = 0x66666667;
constexpr uint32_t k_early_draw = 0x32u;
constexpr uint32_t k_heading_bound = 0x10000u;
constexpr int32_t k_seek_default_attempts = 10;
constexpr int32_t k_seek_selected_attempts = 0x14;
constexpr int32_t k_seek_open_extra = 0x0a;
constexpr int32_t k_seek_near_attempts = 0x0a;
constexpr int32_t k_separation = 0x2710;
constexpr int32_t k_cell_bias = 0x80000;
constexpr int32_t k_cell_shift = 20;
constexpr int32_t k_footprint_shift = 19;
constexpr int32_t k_scatter_script = 0x10;
constexpr uint32_t k_issue_kind = 0x0e;
constexpr uint32_t k_move_kind = 2;
constexpr uint32_t k_fly_kind = 9;
constexpr int32_t k_phase_before = 0x21;
constexpr int32_t k_phase_after = 0x22;
constexpr int32_t k_probe_one = 1;
constexpr int32_t k_probe_zero = 0;
constexpr uint32_t k_probe_ones = 0x00010001u;
constexpr int32_t k_fly_draw = 5;
constexpr int32_t k_fly_add = 4;
constexpr int32_t k_fly_shift = 20;
constexpr int32_t k_gate_second = 0x1e;
constexpr int32_t k_piece_class_limit = 4;
constexpr int32_t k_measure_which = 1;
constexpr int32_t k_progress_which = 2;
constexpr int32_t k_count_which = 4;
constexpr int32_t k_queue_marker = -1;
constexpr int32_t k_commander_slot = 2;

constexpr uint64_t k_seven_tenths_bits = 0x3fe6666666666666ull;
constexpr uint64_t k_one_third_bits = 0x3fd5555555555555ull;
constexpr uint64_t k_hundredth_bits = 0x3f847ae147ae147bull;
constexpr uint64_t k_half_bits = 0x3fe0000000000000ull;
constexpr uint32_t k_five_hundred_bits = 0x43fa0000u;
constexpr uint32_t k_two_bits = 0x40000000u;
constexpr uint32_t k_cost_scale_bits = 0x3b5a740eu;

constexpr const char* k_build_name = "BuildingBuild";
constexpr const char* k_build_name_upper = "BUILDINGBUILD";

template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (fn == nullptr)
        not_implemented(name);
    return fn;
}

[[noreturn]] void end_with(const char* what, const char* name) noexcept {
    std::fprintf(stderr, "%s: %s\n", what, name);
    std::fflush(stderr);
    std::abort();
}

/// A reference that names no record, or a record the routine needs that the
/// caller did not give.
[[noreturn]] void end_missing(const char* name) noexcept {
    end_with("missing record", name);
}

template <typename T>
T& present(T* value, const char* name) {
    if (value == nullptr)
        end_missing(name);
    return *value;
}

[[nodiscard]] int32_t draw(uint32_t& state, uint32_t bound) noexcept {
    return static_cast<int32_t>(oa::base::game_math::random_bounded(state, bound));
}

[[nodiscard]] int32_t wrapping_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t wrapping_sub(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t wrapping_neg(int32_t value) noexcept {
    return static_cast<int32_t>(0u - static_cast<uint32_t>(value));
}

[[nodiscard]] int32_t toward_zero_half(int32_t value) noexcept {
    return (value - (value >> 31)) >> 1;
}

[[nodiscard]] int32_t toward_zero_div16(int32_t value) noexcept {
    const int32_t adjust = (value >> 31) & 0xf;
    return (value + adjust) >> 4;
}

[[nodiscard]] int32_t signed_div5(int32_t value) noexcept {
    const int64_t product = static_cast<int64_t>(value) * static_cast<int64_t>(k_div5_magic);
    int32_t high = static_cast<int32_t>(static_cast<uint64_t>(product) >> 32);
    high >>= 1;
    high += static_cast<int32_t>(static_cast<uint32_t>(high) >> 31);
    return high;
}

[[nodiscard]] int32_t high_square(int32_t value) noexcept {
    const int64_t product = static_cast<int64_t>(value) * static_cast<int64_t>(value);
    return static_cast<int32_t>(static_cast<uint64_t>(product) >> 32);
}

[[nodiscard]] int32_t high_sum(int32_t dx, int32_t dz) noexcept {
    return static_cast<int32_t>(
        static_cast<uint32_t>(high_square(dx)) + static_cast<uint32_t>(high_square(dz))
    );
}

[[nodiscard]] double as_double(uint64_t bits) noexcept {
    return std::bit_cast<double>(bits);
}

[[nodiscard]] float as_float(uint32_t bits) noexcept {
    return std::bit_cast<float>(bits);
}

[[nodiscard]] const KingdomsUnitDef*
definition_at_index(const KingdomsUnitDef* table, int32_t index) noexcept {
    return table + static_cast<std::ptrdiff_t>(index);
}

[[nodiscard]] int32_t cell_axis(int32_t placed, int16_t footprint) noexcept {
    const int32_t shifted = static_cast<int32_t>(
        static_cast<uint32_t>(static_cast<int32_t>(footprint)) << k_footprint_shift
    );
    return wrapping_add(wrapping_sub(placed, shifted), k_cell_bias) >> k_cell_shift;
}

[[nodiscard]] uint32_t pack_words(uint16_t low, uint16_t high) noexcept {
    return static_cast<uint32_t>(low) | (static_cast<uint32_t>(high) << 16);
}

[[nodiscard]] uint32_t unit_cell_word(const KingdomsUnit& unit) noexcept {
    return pack_words(static_cast<uint16_t>(unit.cell[0]), static_cast<uint16_t>(unit.cell[1]));
}

struct AdjustedCell {
    uint32_t cell = 0;
    uint32_t footprint = 0;
};

[[nodiscard]] AdjustedCell adjust_build_cell(
    int32_t placed_x, int32_t placed_z, const KingdomsUnitDef& piece, const KingdomsUnitDef& builder
) noexcept {
    const int32_t raw_x = cell_axis(placed_x, piece.footprint_x);
    const int32_t raw_z = cell_axis(placed_z, piece.footprint_z);
    const auto shrink = static_cast<uint16_t>(builder.build_distance >> 4);
    const auto cell_x = static_cast<uint16_t>(static_cast<uint16_t>(raw_x) - shrink);
    const auto cell_z = static_cast<uint16_t>(static_cast<uint16_t>(raw_z) - shrink);
    const int32_t grown = toward_zero_div16(static_cast<int32_t>(builder.build_distance) << 1);
    const auto foot_x = static_cast<uint16_t>(
        static_cast<uint16_t>(piece.footprint_x) + static_cast<uint16_t>(grown)
    );
    const auto foot_z = static_cast<uint16_t>(
        static_cast<uint16_t>(piece.footprint_z) + static_cast<uint16_t>(grown)
    );
    return {pack_words(cell_x, cell_z), pack_words(foot_x, foot_z)};
}

[[nodiscard]] int32_t high_word_length(double sum_squares) noexcept {
    const int32_t trunc =
        oa::base::game_math::truncate_low32(oa::base::game_math::square_root(sum_squares));
    return static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(trunc) >> 16));
}

[[nodiscard]] double square(int32_t value) noexcept {
    return static_cast<double>(value) * static_cast<double>(value);
}

[[nodiscard]] double planar_squares(int32_t dx, int32_t dz) noexcept {
    return square(dx) + square(dz);
}

[[nodiscard]] int32_t wider(int32_t left, int32_t right) noexcept {
    return left > right ? left : right;
}

void offset_heading(
    CellPoint& dest,
    int32_t origin_x,
    int32_t origin_y,
    int32_t origin_z,
    int32_t magnitude,
    uint32_t heading
) noexcept {
    const auto angle = static_cast<uint16_t>(heading);
    const int32_t sine = oa::base::game_math::sine_scaled(angle, magnitude);
    const int32_t cosine = oa::base::game_math::cosine_scaled(angle, magnitude);
    dest.x = wrapping_add(origin_x, wrapping_neg(sine));
    dest.y = origin_y;
    dest.z = wrapping_add(origin_z, wrapping_neg(cosine));
}

// References.

[[nodiscard]] SquadState& state_of(const SquadLinks& links, const BuildSquad& squad) {
    return present(need(links.state_at, "state_at")(links.context, squad.state), "squad state");
}

[[nodiscard]] BuildSquadTable& table_of(const SquadLinks& links, const BuildSquad& squad) {
    return present(need(links.table_at, "table_at")(links.context, squad.table), "squad table");
}

[[nodiscard]] BuildSquad&
squad_in(const SquadLinks& links, const BuildSquadTable& table, int32_t slot) {
    if (slot < 0 || slot >= squad_table_slot_count)
        end_missing("squad slot");
    return present(need(links.squad_at, "squad_at")(links.context, table.squads[slot]), "squad");
}

[[nodiscard]] KingdomsUnit& unit_on_list(const SquadLinks& links, oa_ref32 position) {
    const oa_ref32 ref = need(links.list_entry, "list_entry")(links.context, position);
    return present(need(links.unit_at, "unit_at")(links.context, ref), "squad unit");
}

[[nodiscard]] const KingdomsPlayerPool&
pool_of(const BuildSiteHooks& hooks, const BuildSquad& squad) {
    const BuildSquadTable& table = table_of(hooks.links, squad);
    const KingdomsPlayer& seat =
        present(need(hooks.links.seat_at, "seat_at")(hooks.links.context, table.seat), "seat");
    return present(
        need(hooks.pool_at, "pool_at")(hooks.context, seat.float_object), "production pool"
    );
}

[[nodiscard]] const KingdomsPlayer&
seat_of_table(const SquadLinks& links, const BuildSquad& squad) {
    const BuildSquadTable& table = table_of(links, squad);
    return present(need(links.seat_at, "seat_at")(links.context, table.seat), "seat");
}

[[nodiscard]] const KingdomsUnitDef&
definition_of(const KingdomsUnit& unit, const BuildSiteHooks& hooks) {
    return present(
        need(hooks.unit_definition, "unit_definition")(hooks.context, unit.def), "unit definition"
    );
}

[[nodiscard]] const KingdomsUnitDef*
definitions_of(const KingdomsGame& game, const BuildSiteHooks& hooks) {
    return &present(
        need(hooks.definition_array, "definition_array")(hooks.context, game.unit_defs),
        "unit definitions"
    );
}

[[nodiscard]] KingdomsOrder* order_of(const BuildSiteHooks& hooks, oa_ref32 ref) {
    if (ref == 0)
        return nullptr;
    return &present(need(hooks.order_at, "order_at")(hooks.context, ref), "order");
}

[[nodiscard]] KingdomsOrder* first_order(const KingdomsUnit& unit, const BuildSiteHooks& hooks) {
    return order_of(hooks, unit.node_list);
}

[[nodiscard]] const KingdomsWeapon*
slot_weapon(const KingdomsUnit& unit, int32_t slot, const BuildSiteHooks& hooks) {
    const oa_ref32 ref = unit.weapons[slot].weapon;
    if (ref == 0)
        return nullptr;
    return &present(need(hooks.weapon_at, "weapon_at")(hooks.context, ref), "weapon");
}

// Routines of other units.

void drop_pieces_if_busy(KingdomsUnit& unit, const BuildSiteHooks& hooks) {
    const KingdomsOrder* order = first_order(unit, hooks);
    if (order != nullptr && (order->marks & k_order_busy) != 0)
        sim_drop_order_pieces(unit, 0, present(hooks.pieces, "order pieces"));
}

[[nodiscard]] bool footprint_legal(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const CellPoint& point,
    const BuildSiteHooks& hooks
) {
    const auto cell = pack_words(
        static_cast<uint16_t>(cell_axis(point.x, unit.footprint_x)),
        static_cast<uint16_t>(cell_axis(point.z, unit.footprint_z))
    );
    int32_t height{};
    const int32_t ok = map_test_move_cells(
        definition,
        hooks.yard,
        unit.slot_index,
        cell,
        k_probe_one,
        k_probe_zero,
        height,
        present(hooks.map_world, "map world"),
        present(hooks.footprint, "footprint calls")
    );
    return ok != 0;
}

void queue_order(
    const BuildSiteHooks& hooks,
    uint8_t script,
    int32_t second,
    KingdomsUnit* unit,
    int32_t fourth,
    const CellPoint* point,
    int32_t sixth,
    int32_t seventh
) {
    need(hooks.queue_script, "queue_script")(
        hooks.context, script, second, unit, fourth, point, sixth, seventh, 0, 0, 0, 0
    );
}

[[nodiscard]] uint8_t choose_script(
    const BuildSiteHooks& hooks,
    const KingdomsGame& game,
    uint32_t kind,
    KingdomsUnit& unit,
    const CellPoint& point
) {
    return sim_choose_order_script(
        present(hooks.choice, "order choice"),
        game,
        hooks.choice_view,
        hooks.assist,
        kind,
        unit,
        nullptr,
        &point,
        0
    );
}

void gather_near(
    const BuildSiteHooks& hooks,
    const BuildSquadTable& table,
    const CellPoint& point,
    int32_t radius,
    NearbyUnitList& out
) {
    sim_insert_sorted(
        static_cast<int32_t>(table.seat_index), point, radius, 0, out, hooks.seat_pictures
    );
}

[[nodiscard]] bool place_piece(
    BuildSquad& squad,
    KingdomsUnit& unit,
    const KingdomsUnitDef& piece,
    const KingdomsUnitDef& builder,
    int32_t mode,
    const CellPoint& position,
    CellPoint& out_point,
    KingdomsGame& game,
    const BuildSiteHooks& hooks
) {
    int32_t radius = 0;
    if (build_search_radius(squad, mode, radius, hooks) == 0)
        return false;
    const uint8_t placed = need(hooks.place_footprint, "place_footprint")(
        hooks.context, squad.seat_index, position, radius, piece, out_point
    );
    if (placed == 0)
        return false;
    const AdjustedCell adjusted = adjust_build_cell(out_point.x, out_point.z, piece, builder);
    if (game.phase_timer.phase_marks != 0) {
        need(hooks.phase_mark, "phase_mark")(hooks.context, game.phase_timer, k_phase_before);
    }
    if (unit.motion == 0)
        end_missing("unit motion");
    void* probe = need(hooks.motion_probe, "motion_probe")(hooks.context, unit.motion);
    bool accepted = true;
    if (probe != nullptr) {
        const uint8_t answer = need(hooks.probe_cell, "probe_cell")(
            hooks.context,
            probe,
            static_cast<int32_t>(unit_cell_word(unit)),
            static_cast<int32_t>(k_probe_ones),
            static_cast<int32_t>(adjusted.cell),
            static_cast<int32_t>(adjusted.footprint),
            k_probe_one,
            k_probe_zero
        );
        accepted = answer != 0;
    }
    if (game.phase_timer.phase_marks != 0) {
        need(hooks.phase_mark, "phase_mark")(hooks.context, game.phase_timer, k_phase_after);
    }
    return accepted;
}

[[nodiscard]] int32_t builder_band_slot(
    const BuildSquadTable& table,
    const CellPoint& point,
    const BuildSiteHooks& hooks,
    bool under_quota
) {
    int32_t best_slot = 0;
    int32_t best_distance = 0;
    for (int32_t slot = builder_slot_first; slot <= builder_slot_last; slot += 2) {
        const BuildSquad& squad = squad_in(hooks.links, table, slot);
        const SquadState& state = state_of(hooks.links, squad);
        if (squad_list_empty(state))
            continue;
        if (under_quota &&
            paired_squad_count(squad, hooks.links) >= state.values[squad_value_quota])
            continue;
        CellPoint at{};
        const uint8_t got = need(hooks.squad_position, "squad_position")(hooks.context, squad, at);
        if (got == 0)
            continue;
        const int32_t sum = high_sum(wrapping_sub(at.x, point.x), wrapping_sub(at.z, point.z));
        if (best_slot == 0 || sum < best_distance) {
            best_slot = slot;
            best_distance = sum;
        }
    }
    return best_slot;
}

} // namespace

uint8_t squad_has_yard_solid_piece(
    const BuildSquad& squad, const KingdomsUnitDef* definitions, const BuildSiteHooks& hooks
) {
    const SquadState& state = state_of(hooks.links, squad);
    oa_ref32 cursor = state.units_begin;
    const oa_ref32 end = state.units_end;
    if (cursor == end)
        return 0;
    while (cursor != end) {
        const KingdomsUnit& unit = unit_on_list(hooks.links, cursor);
        const KingdomsOrder* order = first_order(unit, hooks);
        if (order != nullptr && (order->marks & k_order_busy) != 0) {
            const KingdomsUnitDef* piece = definition_at_index(definitions, order->count);
            if ((piece->capability_flags & OA_KINGDOMS_CAP_YARD_SOLID) != 0)
                return 1;
        }
        cursor += squad_list_entry_bytes;
    }
    return 0;
}

int32_t build_spacing(int32_t mode) noexcept {
    switch (mode) {
    case 0:
        return 14;
    case 1:
        return 10;
    case 2:
        return 7;
    case 3:
        return 5;
    default:
        return 1;
    }
}

int32_t build_spacing_scaled(int32_t mode) noexcept {
    const int32_t spacing = build_spacing(mode);
    return spacing + spacing * 4;
}

uint8_t build_search_radius(
    const BuildSquad& squad, int32_t mode, int32_t& radius, const BuildSiteHooks& hooks
) {
    CellPoint position{};
    const uint8_t got =
        need(hooks.squad_position, "squad_position")(hooks.context, squad, position);
    if (got == 0)
        return 0;
    const int32_t spacing = build_spacing(mode);
    const int32_t measure =
        need(hooks.site_measure, "site_measure")(hooks.context, squad, k_measure_which);
    const double root = oa::base::game_math::square_root(static_cast<double>(measure));
    const int32_t truncated =
        oa::base::game_math::truncate_low32(root * static_cast<double>(spacing));
    int32_t length = toward_zero_half(truncated);
    const int32_t floor = spacing * k_spacing_floor_scale;
    if (floor > length)
        length = floor;
    radius = static_cast<int32_t>(static_cast<uint32_t>(length) << k_radius_shift);
    return 1;
}

void remember_build_unit(BuildSquad& squad, const KingdomsUnit* unit, const SquadLinks& links) {
    SquadState& state = state_of(links, squad);
    if (unit == nullptr || (unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0) {
        state.values[squad_value_saved_slot] = 0;
        return;
    }
    state.values[squad_value_saved_slot] = static_cast<int32_t>(unit->slot_index);
}

KingdomsUnit* saved_build_unit(
    const BuildSquad& squad, KingdomsUnit* pool, KingdomsUnit* pool_end, const SquadLinks& links
) {
    const uint32_t slot =
        static_cast<uint32_t>(state_of(links, squad).values[squad_value_saved_slot]) & 0xffffu;
    if (slot == 0)
        return nullptr;
    // The slot is not negative, so the unit is never below the pool.
    KingdomsUnit* unit = pool + static_cast<std::ptrdiff_t>(slot);
    if (unit > pool_end)
        return nullptr;
    if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return nullptr;
    return unit;
}

int32_t paired_squad_count(const BuildSquad& squad, const SquadLinks& links) {
    const SquadState& state = state_of(links, squad);
    const int32_t own = squad_list_count(state);
    const BuildSquad& paired =
        squad_in(links, table_of(links, squad), state.values[squad_value_paired_slot]);
    // A list with a zero begin counts nothing.
    return wrapping_add(own, squad_list_count(state_of(links, paired)));
}

int32_t open_builder_slot(BuildSquadTable& table, const BuildSiteHooks& hooks) {
    for (int32_t slot = builder_slot_first; slot <= builder_slot_last; slot += 2) {
        const BuildSquad& squad = squad_in(hooks.links, table, slot);
        SquadState& state = state_of(hooks.links, squad);
        if (!squad_list_empty(state))
            continue;
        state.values[squad_value_cleared] = 0;
        need(hooks.note_empty_slot, "note_empty_slot")(hooks.context, table.seat, slot, 0);
        return slot;
    }
    return 0;
}

int32_t find_empty_high_squad_slot(const BuildSquadTable& table, const SquadLinks& links) {
    for (int32_t slot = high_slot_first; slot <= high_slot_last; slot += 2) {
        const BuildSquad& squad = squad_in(links, table, slot);
        if (squad_list_empty(state_of(links, squad)))
            return slot;
    }
    return 0;
}

int32_t nearest_builder_squad(
    const BuildSquadTable& table, const CellPoint& point, const BuildSiteHooks& hooks
) {
    return builder_band_slot(table, point, hooks, false);
}

int32_t nearest_builder_squad_under_quota(
    const BuildSquadTable& table, const CellPoint& point, const BuildSiteHooks& hooks
) {
    return builder_band_slot(table, point, hooks, true);
}

void issue_scattered_build(
    BuildSquad& squad,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    uint32_t& random_state,
    const BuildSiteHooks& hooks
) {
    CellPoint origin{};
    const uint8_t positioned =
        need(hooks.squad_position, "squad_position")(hooks.context, squad, origin);
    if (positioned == 0) {
        need(hooks.query_position, "query_position")(hooks.context, squad.seat_index, origin);
    }
    origin.y = unit.pos_y;
    int32_t radius = 0;
    if (build_search_radius(squad, 0, radius, hooks) == 0)
        radius = k_radius_fallback;

    const KingdomsUnitDef& definition = definition_of(unit, hooks);
    const bool flyer = (definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    CellPoint points[scatter_attempts]{};
    uint8_t legal[scatter_attempts]{};
    bool any_legal = false;
    for (int32_t attempt = 0; attempt < scatter_attempts; ++attempt) {
        const int32_t magnitude = static_cast<int32_t>(
            static_cast<uint32_t>(draw(random_state, static_cast<uint32_t>(radius))) << 16
        );
        const uint32_t heading = static_cast<uint32_t>(draw(random_state, k_heading_bound));
        offset_heading(points[attempt], origin.x, origin.y, origin.z, magnitude, heading);
        if (flyer || footprint_legal(unit, definition, points[attempt], hooks)) {
            legal[attempt] = 1;
            any_legal = true;
        }
    }
    if (!any_legal)
        return;

    // Bounded by the gather's own limit: every unit of ten seats.
    KingdomsUnit* gathered[k_nearby_unit_limit];
    NearbyUnitList near{gathered, 0, k_nearby_unit_limit};
    gather_near(hooks, table_of(hooks.links, squad), origin, radius, near);

    int32_t chosen = 0;
    if (near.count == 0) {
        for (int32_t attempt = 0; attempt < scatter_attempts; ++attempt) {
            if (legal[attempt] != 0) {
                chosen = attempt;
                break;
            }
        }
    } else {
        // The first slot starts as the choice, including when that sample was not legal.
        // A later sample replaces it only when its nearest unit is strictly farther.
        int32_t best = 0;
        for (int32_t attempt = 0; attempt < scatter_attempts; ++attempt) {
            if (legal[attempt] == 0)
                continue;
            int32_t nearest = 0x7fffffff;
            for (int32_t index = 0; index < near.count; ++index) {
                const KingdomsUnit& other = *near.units[index];
                const int32_t sum = high_sum(
                    wrapping_sub(points[attempt].x, other.pos_x),
                    wrapping_sub(points[attempt].z, other.pos_z)
                );
                if (sum < nearest)
                    nearest = sum;
            }
            if (nearest > best) {
                best = nearest;
                chosen = attempt;
            }
        }
    }

    const uint8_t script = choose_script(hooks, game, k_move_kind, unit, points[chosen]);
    if (script == 0)
        return;
    queue_order(hooks, script, 0, &unit, 0, &points[chosen], k_scatter_script, 0);
    if (!flyer)
        return;

    const int32_t fly_magnitude = static_cast<int32_t>(
        static_cast<uint32_t>(draw(random_state, static_cast<uint32_t>(k_fly_draw)) + k_fly_add)
        << k_fly_shift
    );
    const uint32_t fly_heading = static_cast<uint32_t>(draw(random_state, k_heading_bound));
    CellPoint fly{};
    offset_heading(
        fly, points[chosen].x, points[chosen].y, points[chosen].z, fly_magnitude, fly_heading
    );
    const uint8_t fly_script = choose_script(hooks, game, k_fly_kind, unit, fly);
    if (fly_script == 0)
        return;
    queue_order(hooks, fly_script, 1, &unit, 0, &fly, 0, 0);
}

void sim_seek_build_site(
    BuildSquad& squad,
    KingdomsUnit& unit,
    uint32_t commit,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuildSiteHooks& hooks
) {
    // No order, or a first order the queue would drop, skips every one-in-fifty
    // draw and the walk over the selected units, and allows more attempts.
    const KingdomsOrder* order = first_order(unit, hooks);
    const bool unhurried = order == nullptr || (order->marks & k_order_droppable) != 0;
    const bool commit_on = (commit & 0xffu) != 0;
    const bool armed = (unit.flags & OA_KINGDOMS_UNIT_ARMED) != 0;
    const KingdomsUnitDef& definition = definition_of(unit, hooks);
    if ((!commit_on || !armed) && !unhurried) {
        if (draw(random_state, k_early_draw) != 0)
            return;
    }

    CellPoint origin{};
    const uint8_t positioned =
        need(hooks.squad_position, "squad_position")(hooks.context, squad, origin);
    if (positioned == 0) {
        need(hooks.query_position, "query_position")(hooks.context, squad.seat_index, origin);
    }
    origin.y = unit.pos_y;

    int32_t mode = commit_on && armed ? 0 : 1;
    const bool commander = (definition.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0;
    const bool flyer = (definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    const bool builder = (definition.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) != 0;
    if (commander) {
        if (!commit_on)
            mode = 3;
        else
            mode = flyer ? 1 : 2;
    } else if (builder) {
        mode = 2;
    } else if (flyer) {
        mode = 0;
    }

    int32_t radius = 0;
    if (build_search_radius(squad, mode, radius, hooks) == 0)
        radius = k_radius_fallback;
    const auto quarter = definition.max_damage >> k_damage_shift;
    if (static_cast<uint32_t>(static_cast<int32_t>(unit.health)) < quarter) {
        radius = signed_div5(radius);
        if (radius < k_radius_floor)
            radius = k_radius_floor;
    }

    // Both stores are bounded by the gather's own limit: every unit of ten seats.
    KingdomsUnit* gathered[k_nearby_unit_limit];
    NearbyUnitList near{gathered, 0, k_nearby_unit_limit};
    KingdomsUnit* selected[k_nearby_unit_limit];
    int32_t selected_count = 0;
    const KingdomsWeapon* weapon = nullptr;
    const int32_t sight = static_cast<int32_t>(definition.sight_distance);

    if (commit_on && armed) {
        weapon = &present(slot_weapon(unit, 0, hooks), "first weapon");
        const int32_t gather_radius = wrapping_add(wider(sight, weapon->range), radius);
        gather_near(hooks, table_of(hooks.links, squad), origin, gather_radius, near);
        for (int32_t index = 0; index < near.count; ++index) {
            KingdomsUnit* candidate = near.units[index];
            if ((candidate->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
                continue;
            if ((candidate->flags & k_unit_held) != 0)
                continue;
            if ((candidate->flags & k_unit_passed) != 0)
                continue;
            if ((candidate->activity & k_activity_search) != 0)
                continue;
            const uint8_t behavior =
                need(hooks.weapon_behavior, "weapon_behavior")(hooks.context, *weapon);
            if (behavior != 0 && (candidate->flags & k_class_mask) != k_class_mobile)
                continue;
            const int32_t reach =
                need(hooks.weapon_reach, "weapon_reach")(hooks.context, *weapon, *candidate);
            if (reach <= 0)
                continue;
            // The selected units are some of the gathered ones, so the store cannot fill.
            selected[selected_count++] = candidate;
        }

        if (selected_count == 0) {
            if (!unhurried && draw(random_state, k_early_draw) != 0)
                return;
        } else if (!unhurried) {
            for (int32_t index = 0; index < selected_count; ++index) {
                KingdomsUnit* candidate = selected[index];
                const KingdomsOrder* current = first_order(unit, hooks);
                if (current != nullptr && (current->marks & k_order_aimed_unit) != 0 &&
                    current->target != 0 &&
                    need(hooks.links.unit_at, "unit_at")(hooks.links.context, current->target) ==
                        candidate) {
                    if (draw(random_state, k_early_draw) != 0)
                        return;
                    break;
                }
                const int32_t reach = wider(sight, weapon->range);
                if (current != nullptr && (current->marks & k_order_aimed_point) != 0) {
                    const int32_t dx = wrapping_sub(current->pos_x, candidate->pos_x);
                    const int32_t dz = wrapping_sub(current->pos_z, candidate->pos_z);
                    if (high_word_length(planar_squares(dx, dz)) <= reach) {
                        if (draw(random_state, k_early_draw) != 0)
                            return;
                        break;
                    }
                }
                const int32_t dx = wrapping_sub(unit.pos_x, candidate->pos_x);
                const int32_t dz = wrapping_sub(unit.pos_z, candidate->pos_z);
                if (high_word_length(planar_squares(dx, dz)) <= reach) {
                    if (draw(random_state, k_early_draw) != 0)
                        return;
                    break;
                }
            }
        }
    }

    // Each site has its own attempts. Only the first, with selected units, has more.
    CellPoint candidates[2]{};
    for (int32_t found = 0; found < 2; ++found) {
        int32_t limit = k_seek_default_attempts;
        if (found == 0 && selected_count > 0)
            limit = k_seek_selected_attempts + (unhurried ? k_seek_open_extra : 0);
        int32_t counter = 0;
        bool accepted = false;
        do {
            ++counter;
            CellPoint candidate{};
            bool reject = false;
            if (found == 0 && selected_count > 0 && counter < k_seek_selected_attempts) {
                int32_t span = weapon->range;
                if (counter >= k_seek_near_attempts)
                    span = wider(sight, weapon->range);
                const int32_t magnitude = static_cast<int32_t>(
                    static_cast<uint32_t>(draw(random_state, static_cast<uint32_t>(span))) << 16
                );
                const uint32_t heading = static_cast<uint32_t>(draw(random_state, k_heading_bound));
                const int32_t pick = draw(random_state, static_cast<uint32_t>(selected_count));
                const KingdomsUnit& around = *selected[pick];
                offset_heading(
                    candidate, around.pos_x, around.pos_y, around.pos_z, magnitude, heading
                );
                const int32_t dx = wrapping_sub(candidate.x, origin.x);
                const int32_t dy = wrapping_sub(candidate.y, unit.pos_y);
                const int32_t dz = wrapping_sub(candidate.z, origin.z);
                const double squares = square(dz) + square(dy) + square(dx);
                if (high_word_length(squares) > wrapping_add(wider(sight, weapon->range), radius))
                    reject = true;
            } else {
                const int32_t half = toward_zero_half(radius);
                const auto near_draw =
                    static_cast<uint32_t>(draw(random_state, static_cast<uint32_t>(half)));
                const auto far_draw =
                    static_cast<uint32_t>(draw(random_state, static_cast<uint32_t>(radius)));
                const int32_t magnitude = static_cast<int32_t>((near_draw + far_draw) << 16);
                const uint32_t heading = static_cast<uint32_t>(draw(random_state, k_heading_bound));
                offset_heading(candidate, origin.x, unit.pos_y, origin.z, magnitude, heading);
            }
            if (!reject) {
                const int32_t limit_x =
                    static_cast<int32_t>(static_cast<uint32_t>(game.map_pixels_x) << 16);
                const int32_t limit_z =
                    static_cast<int32_t>(static_cast<uint32_t>(game.map_pixels_y) << 16);
                if (candidate.x < 0 || candidate.x >= limit_x || candidate.z < 0 ||
                    candidate.z >= limit_z)
                    reject = true;
            }
            if (!reject && !flyer && !footprint_legal(unit, definition, candidate, hooks))
                reject = true;
            if (!reject && found == 1 &&
                high_sum(
                    wrapping_sub(candidates[0].x, candidate.x),
                    wrapping_sub(candidates[0].z, candidate.z)
                ) < k_separation)
                reject = true;
            if (!reject) {
                candidates[found] = candidate;
                accepted = true;
            }
        } while (!accepted && counter < limit);
        if (!accepted)
            return;
    }

    const uint8_t first = choose_script(hooks, game, k_move_kind, unit, origin);
    const uint8_t second = choose_script(hooks, game, k_move_kind, unit, candidates[0]);
    if (first == 0 || second == 0)
        return;
    if (flyer) {
        const int32_t dx = wrapping_sub(unit.pos_x, origin.x);
        const int32_t dz = wrapping_sub(unit.pos_z, origin.z);
        if (high_word_length(planar_squares(dx, dz)) > radius) {
            queue_order(hooks, first, 0, &unit, 0, &origin, radius, 0);
            queue_order(hooks, second, 1, &unit, 0, &candidates[0], 0, k_queue_marker);
        } else {
            queue_order(hooks, second, 0, &unit, 0, &candidates[0], 0, k_queue_marker);
        }
    } else {
        queue_order(hooks, first, 0, &unit, 0, &origin, radius, 0);
        queue_order(hooks, second, 1, &unit, 0, &candidates[0], 0, k_queue_marker);
    }
    const uint8_t third = choose_script(hooks, game, k_fly_kind, unit, candidates[1]);
    if (third == 0)
        return;
    queue_order(hooks, third, 1, &unit, 0, &candidates[1], 0, 0);
}

void sim_issue_building_build(
    BuildSquad& squad,
    KingdomsUnit& unit,
    uint32_t commit,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuildSiteHooks& hooks
) {
    const float pace = pool_of(hooks, squad).ratio;
    const double tenths = as_double(k_seven_tenths_bits);
    const bool low_pace = !(static_cast<double>(pace) >= tenths);
    CellPoint position{};
    const uint8_t positioned =
        need(hooks.squad_position, "squad_position")(hooks.context, squad, position);
    if (positioned == 0) {
        need(hooks.query_position, "query_position")(hooks.context, squad.seat_index, position);
    }

    const KingdomsUnitDef& self = definition_of(unit, hooks);
    const bool commander = (self.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0;
    const bool commit_on = (commit & 0xffu) != 0;
    bool forced = false;
    bool plain = !commander;
    if (commander) {
        bool tight = false;
        const KingdomsWeapon* third = slot_weapon(unit, k_commander_slot, hooks);
        if (third != nullptr) {
            const float first_cost =
                need(hooks.shot_cost, "shot_cost")(hooks.context, *third, unit);
            if (!(static_cast<double>(first_cost) >= as_double(k_hundredth_bits))) {
                tight = true;
            } else {
                const float second_cost =
                    need(hooks.shot_cost, "shot_cost")(hooks.context, *third, unit);
                if (!(static_cast<double>(second_cost) > static_cast<double>(unit.mana_current)))
                    tight = true;
            }
        }
        int32_t multiplier = 1;
        const double ratio =
            static_cast<double>(unit.mana_current) / static_cast<double>(unit.mana_max);
        if (!(ratio > as_double(k_half_bits)))
            multiplier = 2;
        const uint32_t product = self.max_damage * static_cast<uint32_t>(multiplier);
        const uint32_t divisor = static_cast<uint32_t>((tight ? 2 : 1) * 4);
        const uint32_t threshold = product / divisor;
        const bool below =
            static_cast<uint32_t>(static_cast<int32_t>(unit.health)) < threshold &&
            need(hooks.order_count, "order_count")(hooks.context, squad, k_count_which) > 0;
        if (below) {
            forced = true;
            if (commit_on) {
                drop_pieces_if_busy(unit, hooks);
                issue_scattered_build(squad, unit, game, random_state, hooks);
                return;
            }
        } else {
            const KingdomsOrder* order = first_order(unit, hooks);
            if (order != nullptr) {
                const ScriptKind* kind = &present(
                    need(hooks.order_kind, "order_kind")(hooks.context, order->kind), "script kind"
                );
                if (kind->code == 1)
                    return;
                kind = &present(
                    need(hooks.order_kind, "order_kind")(hooks.context, order->kind), "script kind"
                );
                if (kind->code == 2)
                    return;
            }
            if (commit_on &&
                need(hooks.order_count, "order_count")(hooks.context, squad, k_count_which) == 0) {
                drop_pieces_if_busy(unit, hooks);
                sim_seek_build_site(squad, unit, commit, game, random_state, hooks);
                return;
            }
        }
        const int32_t progress =
            need(hooks.build_progress, "build_progress")(hooks.context, squad, k_progress_which);
        if (progress >= state_of(hooks.links, squad).values[squad_value_threshold]) {
            sim_seek_build_site(squad, unit, commit, game, random_state, hooks);
            return;
        }
        if (game.sim_tick >= table_of(hooks.links, squad).ready_tick) {
            plain = true;
        } else if (forced) {
            issue_scattered_build(squad, unit, game, random_state, hooks);
            return;
        } else {
            sim_seek_build_site(squad, unit, commit, game, random_state, hooks);
            return;
        }
    }

    if (plain) {
        const KingdomsOrder* order = first_order(unit, hooks);
        if (order != nullptr && (order->marks & k_order_busy) != 0)
            return;
        forced = false;
        const KingdomsUnitDef* table = definitions_of(game, hooks);
        uint32_t piece = 0;
        bool place_first = !low_pace;
        if (!low_pace) {
            piece =
                need(hooks.piece_index, "piece_index")(hooks.context, squad.seat_index, unit, 0);
            if ((piece & 0xffffu) == 0)
                place_first = false;
        }
        CellPoint placed{};
        if (place_first) {
            const KingdomsUnitDef* piece_def =
                definition_at_index(table, static_cast<int32_t>(piece & 0xffffu));
            bool skip = false;
            if (piece_def->bmcode == 0 && static_cast<int32_t>(piece_def->build_list_a) > 0) {
                const SquadState& state = state_of(hooks.links, squad);
                for (oa_ref32 at = state.units_begin; at != state.units_end;
                     at += squad_list_entry_bytes) {
                    const KingdomsUnit& member = unit_on_list(hooks.links, at);
                    if (member.type_index == static_cast<uint16_t>(piece)) {
                        // The id is asked for only when the member has an order.
                        const KingdomsOrder* member_order = first_order(member, hooks);
                        const bool building =
                            member_order != nullptr &&
                            member_order->kind ==
                                need(hooks.order_id, "order_id")(hooks.context, k_build_name);
                        if (!building) {
                            piece = 0;
                            skip = true;
                            break;
                        }
                    }
                }
            }
            if (!skip) {
                const bool special =
                    piece_def->bmcode == 0 &&
                    (piece_def->trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0 &&
                    piece_def->build_list_a == 0;
                if (special && commander) {
                    const int32_t kind = need(hooks.piece_class, "piece_class")(
                        hooks.context, squad.seat_index, piece
                    );
                    if (kind >= k_piece_class_limit)
                        skip = true;
                }
                if (!skip) {
                    int32_t mode = special ? 1 : 2;
                    if (commander) {
                        const int32_t kind = need(hooks.piece_class, "piece_class")(
                            hooks.context, squad.seat_index, piece
                        );
                        mode = 2 + (kind != 0 ? 1 : 0);
                    }
                    if (place_piece(
                            squad, unit, *piece_def, self, mode, position, placed, game, hooks
                        ))
                        forced = true;
                }
            }
        }

        bool second_ok = false;
        const uint32_t piece_two =
            need(hooks.piece_index, "piece_index")(hooks.context, squad.seat_index, unit, 1);
        if ((piece_two & 0xffffu) != 0 && squad_has_yard_solid_piece(squad, table, hooks) == 0) {
            const KingdomsUnitDef* piece_def =
                definition_at_index(table, static_cast<int32_t>(piece_two & 0xffffu));
            const int32_t mode = commander ? 2 : 1;
            CellPoint second{};
            if (place_piece(squad, unit, *piece_def, self, mode, position, second, game, hooks)) {
                placed = second;
                piece = piece_two;
                second_ok = true;
            }
        }
        if (forced || second_ok) {
            const uint8_t script = choose_script(hooks, game, k_issue_kind, unit, placed);
            if (script != 0) {
                queue_order(
                    hooks, script, 0, &unit, 0, &placed, static_cast<int32_t>(piece & 0xffffu), 1
                );
            }
        }
    }
    sim_seek_build_site(squad, unit, commit, game, random_state, hooks);
}

void sim_gate_building_build(
    const BuildSquad& squad,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    uint32_t& random_state,
    const BuildSiteHooks& hooks
) {
    const float pace = pool_of(hooks, squad).ratio;
    const double product = as_double(k_seven_tenths_bits) * as_double(k_one_third_bits);
    if (product > static_cast<double>(pace))
        return;
    const KingdomsOrder* order = first_order(unit, hooks);
    while (order != nullptr) {
        const uint8_t id = need(hooks.order_id, "order_id")(hooks.context, k_build_name_upper);
        if (order->kind == id)
            return;
        order = order_of(hooks, order->next);
    }
    const uint32_t piece =
        need(hooks.piece_index, "piece_index")(hooks.context, squad.seat_index, unit, 0);
    if ((piece & 0xffffu) == 0)
        return;
    const KingdomsUnitDef* definition =
        definition_at_index(definitions_of(game, hooks), static_cast<int32_t>(piece & 0xffffu));
    const double tenths = as_double(k_seven_tenths_bits);
    if (!(static_cast<double>(pace) >= tenths)) {
        const float five_hundred = as_float(k_five_hundred_bits);
        if (static_cast<double>(definition->build_cost) > static_cast<double>(five_hundred)) {
            const double value =
                (static_cast<double>(definition->build_cost) - static_cast<double>(five_hundred)) *
                    static_cast<double>(as_float(k_cost_scale_bits)) +
                static_cast<double>(as_float(k_two_bits));
            const int32_t bound = oa::base::game_math::truncate_low32(value);
            if (draw(random_state, static_cast<uint32_t>(bound)) != 0) {
                const int32_t roll =
                    draw(random_state, static_cast<uint32_t>(k_gate_second)) + k_gate_second;
                if (static_cast<int32_t>(seat_of_table(hooks.links, squad).unit_limit) < roll)
                    return;
            }
        }
    }
    sim_issue_build_by_name(
        definition->unitname,
        unit,
        1,
        game,
        present(hooks.pieces, "order pieces"),
        present(hooks.build_by_name, "build-by-name calls")
    );
}

} // namespace oa::kingdoms::sim::orders
