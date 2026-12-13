// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Issuing a building and seeking a site.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::orders {
namespace {

/// Busy order. The node record does not name this bit yet.
constexpr uint32_t k_node_busy = 0x8u;
/// Order aimed at a unit. The node record does not name this bit yet.
constexpr uint32_t k_node_aimed_unit = 0x200u;
/// Order aimed at a point. The node record does not name this bit yet.
constexpr uint32_t k_node_aimed_point = 0x400u;
/// Order that still blocks another build. The node record does not name this bit yet.
constexpr uint32_t k_node_blocking = 0x2000u;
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
constexpr int32_t k_issue_kind = 0x0e;
constexpr int32_t k_move_kind = 2;
constexpr int32_t k_fly_kind = 9;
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

[[noreturn]] void end_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

[[nodiscard]] int32_t draw(uint32_t& state, uint32_t bound) noexcept {
    return static_cast<int32_t>(oa::base::game_math::random_bounded(state, bound));
}

[[nodiscard]] int32_t wrapping_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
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

[[nodiscard]] int32_t pointer_bytes(const void* end, const void* begin) noexcept {
    const uint32_t bytes = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(end)) -
                           static_cast<uint32_t>(reinterpret_cast<uintptr_t>(begin));
    return static_cast<int32_t>(bytes);
}

[[nodiscard]] bool
units_empty(const KingdomsUnit* const* begin, const KingdomsUnit* const* end) noexcept {
    if (begin == nullptr)
        return true;
    return (static_cast<uint32_t>(pointer_bytes(end, begin)) & 0xfffffffcu) == 0u;
}

[[nodiscard]] int32_t
units_count(const KingdomsUnit* const* begin, const KingdomsUnit* const* end) noexcept {
    if (begin == nullptr)
        return 0;
    return pointer_bytes(end, begin) >> 2;
}

[[nodiscard]] const KingdomsUnitDef*
definition_at_index(const KingdomsUnitDef* table, int32_t index) noexcept {
    const auto stride = static_cast<std::ptrdiff_t>(sizeof(KingdomsUnitDef));
    return reinterpret_cast<const KingdomsUnitDef*>(
        reinterpret_cast<const std::uint8_t*>(table) + static_cast<std::ptrdiff_t>(index) * stride
    );
}

[[nodiscard]] int32_t cell_axis(int32_t placed, int16_t footprint) noexcept {
    const int32_t shifted = static_cast<int32_t>(
        static_cast<uint32_t>(static_cast<int32_t>(footprint)) << k_footprint_shift
    );
    return (placed - shifted + k_cell_bias) >> k_cell_shift;
}

[[nodiscard]] uint32_t pack_words(uint16_t low, uint16_t high) noexcept {
    return static_cast<uint32_t>(low) | (static_cast<uint32_t>(high) << 16);
}

[[nodiscard]] uint32_t unit_cell_word(const KingdomsUnit& unit) noexcept {
    return pack_words(static_cast<uint16_t>(unit.cell[0]), static_cast<uint16_t>(unit.cell[1]));
}

[[nodiscard]] uint32_t slot_word(const KingdomsUnit& unit) noexcept {
    const int32_t shifted = static_cast<int32_t>(
        static_cast<uint32_t>(static_cast<int32_t>(unit.footprint_z)) << k_footprint_shift
    );
    return (static_cast<uint32_t>(shifted) & 0xffff0000u) | unit.slot_index;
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

[[nodiscard]] double planar_squares(int32_t dx, int32_t dz) noexcept {
    return static_cast<double>(dx) * static_cast<double>(dx) +
           static_cast<double>(dz) * static_cast<double>(dz);
}

[[nodiscard]] int32_t wider(int32_t left, int32_t right) noexcept {
    return left > right ? left : right;
}

void offset_heading(
    SitePoint& dest,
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

[[nodiscard]] const KingdomsUnitDef&
definition_of(const KingdomsUnit& unit, const BuildSiteHooks& hooks) {
    const KingdomsUnitDef* definition =
        need(hooks.unit_definition, "unit_definition")(hooks.context, unit);
    if (definition == nullptr)
        not_implemented("unit_definition");
    return *definition;
}

[[nodiscard]] BuildOrderNode* node_of(const KingdomsUnit& unit, const BuildSiteHooks& hooks) {
    return need(hooks.order_node, "order_node")(hooks.context, unit);
}

void clear_if_busy(KingdomsUnit& unit, const BuildSiteHooks& hooks) {
    const BuildOrderNode* node = node_of(unit, hooks);
    if (node != nullptr && (node->flags & k_node_busy) != 0)
        need(hooks.clear_order, "clear_order")(hooks.context, unit, 0);
}

[[nodiscard]] bool footprint_legal(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const SitePoint& point,
    const BuildSiteHooks& hooks
) {
    const auto cell = pack_words(
        static_cast<uint16_t>(cell_axis(point.x, unit.footprint_x)),
        static_cast<uint16_t>(cell_axis(point.z, unit.footprint_z))
    );
    const int32_t ok = need(hooks.footprint_ok, "footprint_ok")(
        hooks.context, definition, slot_word(unit), cell, k_probe_one, k_probe_zero
    );
    return ok != 0;
}

void queue_order(
    const BuildSiteHooks& hooks,
    uint32_t word,
    int32_t second,
    KingdomsUnit* unit,
    int32_t fourth,
    const SitePoint* point,
    int32_t sixth,
    int32_t seventh
) {
    need(hooks.queue_script, "queue_script")(
        hooks.context, word, second, unit, fourth, point, sixth, seventh, 0, 0, 0, 0
    );
}

[[nodiscard]] uint8_t* start_script(
    const BuildSiteHooks& hooks,
    uint8_t* slot,
    int32_t kind,
    KingdomsUnit* unit,
    const SitePoint* point
) {
    return need(hooks.begin_script, "begin_script")(hooks.context, slot, kind, unit, 0, point, 0);
}

[[nodiscard]] bool place_piece(
    BuildSquad& squad,
    KingdomsUnit& unit,
    const KingdomsUnitDef& piece,
    const KingdomsUnitDef& builder,
    int32_t mode,
    const SitePoint& position,
    SitePoint& out_point,
    KingdomsGame& game,
    const BuildSiteHooks& hooks
) {
    int32_t radius = 0;
    if (build_search_radius(squad, mode, radius, hooks) == 0)
        return false;
    const uint8_t placed = need(hooks.place_footprint, "place_footprint")(
        hooks.context, squad.query, position, radius, piece, out_point
    );
    if (placed == 0)
        return false;
    const AdjustedCell adjusted = adjust_build_cell(out_point.x, out_point.z, piece, builder);
    if (game.phase_timer.phase_marks != 0) {
        need(hooks.phase_mark, "phase_mark")(hooks.context, game.phase_timer, k_phase_before);
    }
    // A null word at motion plus four accepts the cell. The motion reference itself is required.
    void* probe = need(hooks.motion_probe, "motion")(hooks.context, unit);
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
    const SitePoint& point,
    const BuildSiteHooks& hooks,
    bool under_quota
) {
    int32_t best_slot = 0;
    int32_t best_distance = 0;
    for (int32_t slot = builder_slot_first; slot <= builder_slot_last; slot += 2) {
        const BuildSquad* squad = table.squads[slot];
        const SquadState* state = squad->state;
        if (units_empty(state->units_begin, state->units_end))
            continue;
        if (under_quota && paired_squad_count(*squad) >= state->quota)
            continue;
        SitePoint at{};
        const uint8_t got = need(hooks.squad_position, "squad_position")(hooks.context, *squad, at);
        if (got == 0)
            continue;
        const int32_t sum = high_sum(at.x - point.x, at.z - point.z);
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
    KingdomsUnit* const* cursor = squad.state->units_begin;
    KingdomsUnit* const* const end = squad.state->units_end;
    if (cursor == end)
        return 0;
    while (cursor != end) {
        KingdomsUnit* const unit = *cursor;
        const BuildOrderNode* node = node_of(*unit, hooks);
        if (node != nullptr && (node->flags & k_node_busy) != 0) {
            const KingdomsUnitDef* piece = definition_at_index(definitions, node->piece_index);
            if ((piece->capability_flags & OA_KINGDOMS_CAP_YARD_SOLID) != 0)
                return 1;
        }
        ++cursor;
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
    SitePoint position{};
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

void remember_build_unit(BuildSquad& squad, const KingdomsUnit* unit) noexcept {
    if (unit == nullptr || (unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0) {
        squad.state->saved_slot = 0;
        return;
    }
    squad.state->saved_slot = unit->slot_index;
}

KingdomsUnit*
saved_build_unit(const BuildSquad& squad, KingdomsUnit* pool, KingdomsUnit* pool_end) noexcept {
    const uint32_t slot = squad.state->saved_slot & 0xffffu;
    if (slot == 0)
        return nullptr;
    auto* unit = reinterpret_cast<KingdomsUnit*>(
        reinterpret_cast<std::uint8_t*>(pool) +
        static_cast<std::size_t>(slot) * sizeof(KingdomsUnit)
    );
    const auto address = reinterpret_cast<uintptr_t>(unit);
    const auto first = reinterpret_cast<uintptr_t>(pool);
    const auto last = reinterpret_cast<uintptr_t>(pool_end);
    if (unit == nullptr || address < first || address > last)
        return nullptr;
    if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return nullptr;
    return unit;
}

int32_t paired_squad_count(const BuildSquad& squad) noexcept {
    const int32_t own = units_count(squad.state->units_begin, squad.state->units_end);
    const BuildSquad* paired = squad.parent->squads[squad.state->paired_index];
    const SquadState* other = paired->state;
    if (other->units_begin == nullptr)
        return own;
    return own + units_count(other->units_begin, other->units_end);
}

int32_t open_builder_slot(BuildSquadTable& table, const BuildSiteHooks& hooks) {
    for (int32_t slot = builder_slot_first; slot <= builder_slot_last; slot += 2) {
        BuildSquad* squad = table.squads[slot];
        SquadState* state = squad->state;
        if (!units_empty(state->units_begin, state->units_end))
            continue;
        state->cleared = 0;
        need(hooks.note_empty_slot, "note_empty_slot")(hooks.context, table.inner, slot, 0);
        return slot;
    }
    return 0;
}

int32_t find_empty_high_squad_slot(const BuildSquadTable& table) noexcept {
    for (int32_t slot = high_slot_first; slot <= high_slot_last; slot += 2) {
        const BuildSquad* squad = table.squads[slot];
        const SquadState* state = squad->state;
        if (units_empty(state->units_begin, state->units_end))
            return slot;
    }
    return 0;
}

int32_t nearest_builder_squad(
    const BuildSquadTable& table, const SitePoint& point, const BuildSiteHooks& hooks
) {
    return builder_band_slot(table, point, hooks, false);
}

int32_t nearest_builder_squad_under_quota(
    const BuildSquadTable& table, const SitePoint& point, const BuildSiteHooks& hooks
) {
    return builder_band_slot(table, point, hooks, true);
}

void issue_scattered_build(
    BuildSquad& squad, KingdomsUnit& unit, uint32_t& random_state, const BuildSiteHooks& hooks
) {
    SitePoint origin{};
    const uint8_t positioned =
        need(hooks.squad_position, "squad_position")(hooks.context, squad, origin);
    if (positioned == 0) {
        need(hooks.query_position, "query_position")(hooks.context, squad.query, origin);
    }
    origin.y = unit.pos_y;
    int32_t radius = 0;
    if (build_search_radius(squad, 0, radius, hooks) == 0)
        radius = k_radius_fallback;

    const KingdomsUnitDef& definition = definition_of(unit, hooks);
    const bool flyer = (definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    SitePoint points[scatter_attempts]{};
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

    const uint8_t marker =
        static_cast<uint8_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&unit)) >> 24);
    KingdomsUnit* gathered[nearby_unit_limit]{};
    int32_t gathered_count = 0;
    need(hooks.gather_units, "gather_units")(
        hooks.context,
        squad.parent->seat_byte,
        origin,
        radius,
        0,
        gathered,
        nearby_unit_limit,
        gathered_count,
        marker
    );
    if (gathered_count > nearby_unit_limit)
        end_full("nearby units");

    int32_t chosen = 0;
    if (gathered_count == 0) {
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
            for (int32_t index = 0; index < gathered_count; ++index) {
                const KingdomsUnit* other = gathered[index];
                const int32_t sum =
                    high_sum(points[attempt].x - other->pos_x, points[attempt].z - other->pos_z);
                if (sum < nearest)
                    nearest = sum;
            }
            if (nearest > best) {
                best = nearest;
                chosen = attempt;
            }
        }
    }

    uint8_t script_slot = 1;
    uint8_t* started = start_script(hooks, &script_slot, k_move_kind, &unit, &points[chosen]);
    if (*started == 0)
        return;
    // With no gathered units the upper bits of this word were never stored. They stay zero.
    const uint32_t stored = gathered_count > 0 ? static_cast<uint32_t>(gathered_count) : 0u;
    const uint32_t script_word = (stored & 0xffffff00u) | *started;
    queue_order(hooks, script_word, 0, &unit, 0, &points[chosen], k_scatter_script, 0);
    if (!flyer)
        return;

    const int32_t fly_magnitude = static_cast<int32_t>(
        static_cast<uint32_t>(draw(random_state, static_cast<uint32_t>(k_fly_draw)) + k_fly_add)
        << k_fly_shift
    );
    const uint32_t fly_heading = static_cast<uint32_t>(draw(random_state, k_heading_bound));
    SitePoint fly{};
    offset_heading(
        fly, points[chosen].x, points[chosen].y, points[chosen].z, fly_magnitude, fly_heading
    );
    const uint32_t unit_bits = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&unit));
    uint8_t fly_slot = static_cast<uint8_t>(unit_bits >> 24);
    uint8_t* fly_started = start_script(hooks, &fly_slot, k_fly_kind, &unit, &fly);
    if (*fly_started == 0)
        return;
    const uint32_t fly_word =
        (unit_bits & 0x00ffff00u) | (static_cast<uint32_t>(fly_slot) << 24) | *fly_started;
    queue_order(hooks, fly_word, 1, &unit, 0, &fly, 0, 0);
}

void sim_seek_build_site(
    BuildSquad& squad,
    KingdomsUnit& unit,
    uint32_t commit,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuildSiteHooks& hooks
) {
    const BuildOrderNode* node = node_of(unit, hooks);
    const bool open_order = node == nullptr || (node->flags & k_node_blocking) == 0;
    const bool commit_on = (commit & 0xffu) != 0;
    const bool armed = (unit.flags & OA_KINGDOMS_UNIT_ARMED) != 0;
    const KingdomsUnitDef& definition = definition_of(unit, hooks);
    if ((!commit_on || !armed) && !open_order) {
        if (draw(random_state, k_early_draw) != 0)
            return;
    }

    SitePoint origin{};
    const uint8_t positioned =
        need(hooks.squad_position, "squad_position")(hooks.context, squad, origin);
    if (positioned == 0) {
        need(hooks.query_position, "query_position")(hooks.context, squad.query, origin);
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

    KingdomsUnit* gathered[nearby_unit_limit]{};
    int32_t gathered_count = 0;
    uint8_t gather_marker = 0;
    KingdomsUnit* selected[nearby_unit_limit]{};
    int32_t selected_count = 0;
    const KingdomsWeapon* weapon = nullptr;
    const int32_t sight = static_cast<int32_t>(definition.sight_distance);

    if (commit_on && armed) {
        weapon = need(hooks.slot_weapon, "slot_weapon")(hooks.context, unit, 0);
        if (weapon == nullptr)
            not_implemented("slot_weapon");
        const int32_t gather_radius = wider(sight, weapon->range) + radius;
        gather_marker = static_cast<uint8_t>(commit >> 24);
        need(hooks.gather_units, "gather_units")(
            hooks.context,
            squad.parent->seat_byte,
            origin,
            gather_radius,
            0,
            gathered,
            nearby_unit_limit,
            gathered_count,
            gather_marker
        );
        if (gathered_count > nearby_unit_limit)
            end_full("nearby units");
        for (int32_t index = 0; index < gathered_count; ++index) {
            KingdomsUnit* candidate = gathered[index];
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
            if (selected_count >= nearby_unit_limit)
                end_full("selected units");
            selected[selected_count++] = candidate;
        }

        const auto give_up = [&]() {
            need(hooks.release_nearby, "release_nearby")(
                hooks.context, gathered, gathered_count, gather_marker
            );
        };
        if (selected_count == 0) {
            if (!open_order && draw(random_state, k_early_draw) != 0) {
                give_up();
                return;
            }
        } else if (!open_order) {
            for (int32_t index = 0; index < selected_count; ++index) {
                KingdomsUnit* candidate = selected[index];
                const BuildOrderNode* current = node_of(unit, hooks);
                if (current != nullptr && (current->flags & k_node_aimed_unit) != 0 &&
                    current->target_unit == candidate) {
                    if (draw(random_state, k_early_draw) != 0) {
                        give_up();
                        return;
                    }
                    break;
                }
                const int32_t reach = wider(sight, weapon->range);
                if (current != nullptr && (current->flags & k_node_aimed_point) != 0) {
                    const int32_t dx = current->target_x - candidate->pos_x;
                    const int32_t dz = current->target_z - candidate->pos_z;
                    if (high_word_length(planar_squares(dx, dz)) <= reach) {
                        if (draw(random_state, k_early_draw) != 0) {
                            give_up();
                            return;
                        }
                        break;
                    }
                }
                const int32_t dx = unit.pos_x - candidate->pos_x;
                const int32_t dz = unit.pos_z - candidate->pos_z;
                if (high_word_length(planar_squares(dx, dz)) <= reach) {
                    if (draw(random_state, k_early_draw) != 0)
                        return;
                    break;
                }
            }
        }
    }

    const auto release = [&]() {
        need(hooks.release_nearby, "release_nearby")(
            hooks.context, gathered, gathered_count, gather_marker
        );
    };

    int32_t limit = k_seek_default_attempts;
    if (selected_count > 0)
        limit = k_seek_selected_attempts + (open_order ? k_seek_open_extra : 0);
    SitePoint candidates[2]{};
    int32_t found = 0;
    int32_t counter = 0;
    while (found < 2) {
        ++counter;
        SitePoint candidate{};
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
            KingdomsUnit* around = selected[pick];
            offset_heading(
                candidate, around->pos_x, around->pos_y, around->pos_z, magnitude, heading
            );
            const int32_t dx = candidate.x - origin.x;
            const int32_t dy = candidate.y - unit.pos_y;
            const int32_t dz = candidate.z - origin.z;
            const double squares =
                planar_squares(dx, dz) + static_cast<double>(dy) * static_cast<double>(dy);
            if (high_word_length(squares) > wider(sight, weapon->range) + radius)
                reject = true;
        } else {
            const int32_t half = toward_zero_half(radius);
            const uint32_t summed =
                static_cast<uint32_t>(draw(random_state, static_cast<uint32_t>(half))) +
                static_cast<uint32_t>(draw(random_state, static_cast<uint32_t>(radius)));
            const int32_t magnitude = static_cast<int32_t>(summed << 16);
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
            high_sum(candidates[0].x - candidate.x, candidates[0].z - candidate.z) < k_separation)
            reject = true;
        if (reject) {
            if (counter < limit)
                continue;
            release();
            return;
        }
        candidates[found] = candidate;
        ++found;
    }

    uint8_t script_slot = static_cast<uint8_t>(commit >> 24);
    uint8_t* first = start_script(hooks, &script_slot, k_move_kind, &unit, &origin);
    const uint8_t first_byte = *first;
    uint8_t* second = start_script(hooks, &script_slot, k_move_kind, &unit, &candidates[0]);
    const uint8_t second_byte = *second;
    if (first_byte == 0 || second_byte == 0)
        return;
    const uint32_t unit_bits = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&unit));
    const uint32_t script_one = (unit_bits & 0xffffff00u) | first_byte;
    const uint32_t script_two = (commit & 0xffffff00u) | second_byte;
    if (flyer) {
        const int32_t dx = unit.pos_x - origin.x;
        const int32_t dz = unit.pos_z - origin.z;
        if (high_word_length(planar_squares(dx, dz)) > radius) {
            queue_order(hooks, script_one, 0, &unit, 0, &origin, radius, 0);
            queue_order(hooks, script_two, 1, &unit, 0, &candidates[0], 0, k_queue_marker);
        } else {
            queue_order(hooks, script_two, 0, &unit, 0, &candidates[0], 0, k_queue_marker);
        }
    } else {
        queue_order(hooks, script_one, 0, &unit, 0, &origin, radius, 0);
        queue_order(hooks, script_two, 1, &unit, 0, &candidates[0], 0, k_queue_marker);
    }
    uint8_t* third = start_script(hooks, &script_slot, k_fly_kind, &unit, &candidates[1]);
    if (*third == 0) {
        release();
        return;
    }
    const uint32_t script_three = (commit & 0xffffff00u) | *third;
    queue_order(hooks, script_three, 1, &unit, 0, &candidates[1], 0, 0);
}

void sim_issue_building_build(
    BuildSquad& squad,
    KingdomsUnit& unit,
    uint32_t commit,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuildSiteHooks& hooks
) {
    const float pace = squad.parent->inner->pace->level;
    const double tenths = as_double(k_seven_tenths_bits);
    const bool low_pace = !(static_cast<double>(pace) >= tenths);
    SitePoint position{};
    const uint8_t positioned =
        need(hooks.squad_position, "squad_position")(hooks.context, squad, position);
    if (positioned == 0) {
        need(hooks.query_position, "query_position")(hooks.context, squad.query, position);
    }

    const KingdomsUnitDef& self = definition_of(unit, hooks);
    const bool commander = (self.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0;
    const bool commit_on = (commit & 0xffu) != 0;
    bool forced = false;
    bool plain = !commander;
    if (commander) {
        bool tight = false;
        const KingdomsWeapon* third =
            need(hooks.slot_weapon, "slot_weapon")(hooks.context, unit, 2);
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
        const float ratio = unit.mana_current / unit.mana_max;
        if (!(static_cast<double>(ratio) > as_double(k_half_bits)))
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
                clear_if_busy(unit, hooks);
                issue_scattered_build(squad, unit, random_state, hooks);
                return;
            }
        } else {
            const BuildOrderNode* node = node_of(unit, hooks);
            if (node != nullptr) {
                const BuildOrderKind* kind =
                    need(hooks.order_kind, "order_kind")(hooks.context, *node);
                if (kind->code == 1)
                    return;
                kind = need(hooks.order_kind, "order_kind")(hooks.context, *node);
                if (kind->code == 2)
                    return;
            }
            if (commit_on &&
                need(hooks.order_count, "order_count")(hooks.context, squad, k_count_which) == 0) {
                clear_if_busy(unit, hooks);
                sim_seek_build_site(squad, unit, commit, game, random_state, hooks);
                return;
            }
        }
        const int32_t progress =
            need(hooks.build_progress, "build_progress")(hooks.context, squad, k_progress_which);
        if (progress >= squad.state->threshold) {
            sim_seek_build_site(squad, unit, commit, game, random_state, hooks);
            return;
        }
        if (game.sim_tick >= squad.parent->ready_tick) {
            plain = true;
        } else if (forced) {
            issue_scattered_build(squad, unit, random_state, hooks);
            return;
        } else {
            sim_seek_build_site(squad, unit, commit, game, random_state, hooks);
            return;
        }
    }

    if (plain) {
        const BuildOrderNode* node = node_of(unit, hooks);
        if (node != nullptr && (node->flags & k_node_busy) != 0)
            return;
        forced = false;
        const KingdomsUnitDef* table =
            need(hooks.definition_table, "definition_table")(hooks.context, game);
        uint32_t piece = 0;
        bool place_first = !low_pace;
        if (!low_pace) {
            piece = need(hooks.piece_index, "piece_index")(hooks.context, squad.query, unit, 0);
            if ((piece & 0xffffu) == 0)
                place_first = false;
        }
        SitePoint placed{};
        if (place_first) {
            const KingdomsUnitDef* piece_def =
                definition_at_index(table, static_cast<int32_t>(piece & 0xffffu));
            bool skip = false;
            if (piece_def->bmcode == 0 && static_cast<int32_t>(piece_def->build_list_a) > 0) {
                KingdomsUnit* const* cursor = squad.state->units_begin;
                KingdomsUnit* const* const end = squad.state->units_end;
                while (cursor != end) {
                    KingdomsUnit* member = *cursor;
                    if (member->type_index == static_cast<uint16_t>(piece)) {
                        const BuildOrderNode* member_node = node_of(*member, hooks);
                        const uint8_t id =
                            need(hooks.order_id, "order_id")(hooks.context, k_build_name);
                        if (member_node == nullptr || member_node->command != id) {
                            piece = 0;
                            skip = true;
                            break;
                        }
                    }
                    ++cursor;
                }
            }
            if (!skip) {
                const bool special =
                    piece_def->bmcode == 0 &&
                    (piece_def->trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0 &&
                    piece_def->build_list_a == 0;
                if (special && commander) {
                    const int32_t kind =
                        need(hooks.piece_class, "piece_class")(hooks.context, squad.query, piece);
                    if (kind >= k_piece_class_limit)
                        skip = true;
                }
                if (!skip) {
                    int32_t mode = special ? 1 : 2;
                    if (commander) {
                        const int32_t kind = need(hooks.piece_class, "piece_class")(
                            hooks.context, squad.query, piece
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
            need(hooks.piece_index, "piece_index")(hooks.context, squad.query, unit, 1);
        if ((piece_two & 0xffffu) != 0 && squad_has_yard_solid_piece(squad, table, hooks) == 0) {
            const KingdomsUnitDef* piece_def =
                definition_at_index(table, static_cast<int32_t>(piece_two & 0xffffu));
            const int32_t mode = commander ? 2 : 1;
            SitePoint second{};
            if (place_piece(squad, unit, *piece_def, self, mode, position, second, game, hooks)) {
                placed = second;
                piece = piece_two;
                second_ok = true;
            }
        }
        if (forced || second_ok) {
            uint8_t flag = forced ? 1 : 0;
            uint8_t* started = start_script(hooks, &flag, k_issue_kind, &unit, &placed);
            if (*started != 0) {
                const uint32_t unit_bits =
                    static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&unit));
                const uint32_t word =
                    (unit_bits & 0x00ffff00u) | (static_cast<uint32_t>(flag) << 24) | *started;
                queue_order(
                    hooks, word, 0, &unit, 0, &placed, static_cast<int32_t>(piece & 0xffffu), 1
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
    const float pace = squad.parent->inner->pace->level;
    const double product = as_double(k_seven_tenths_bits) * as_double(k_one_third_bits);
    if (product > static_cast<double>(pace))
        return;
    const BuildOrderNode* node = node_of(unit, hooks);
    while (node != nullptr) {
        const uint8_t id = need(hooks.order_id, "order_id")(hooks.context, k_build_name_upper);
        if (node->command == id)
            return;
        node = node->next;
    }
    const uint32_t piece =
        need(hooks.piece_index, "piece_index")(hooks.context, squad.query, unit, 0);
    if ((piece & 0xffffu) == 0)
        return;
    const KingdomsUnitDef* definition = need(hooks.definition_at, "definition_at")(
        hooks.context, game, static_cast<uint16_t>(piece)
    );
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
                if (static_cast<int32_t>(squad.parent->inner->draw_word) < roll)
                    return;
            }
        }
    }
    need(hooks.issue_by_name, "issue_by_name")(hooks.context, definition->unitname, unit, 1);
}

} // namespace oa::kingdoms::sim::orders
