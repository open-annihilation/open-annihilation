// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL follow, landing, pickup, and the landing pad.

#include "oa/kingdoms/sim/orders/landing_orders.hpp"

#include "oa/base/game_math.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::orders {
namespace {

constexpr int32_t map_edge = 0x00c00000;
constexpr int32_t map_margin = 0xff40;
constexpr int32_t pull_reach = 0x03200000;
constexpr int32_t hold_bits = 0x700;
constexpr int32_t seek_mark = 8;
constexpr int32_t seek_bits = 0x728;
constexpr int32_t far_bit = 0x08000000;
constexpr int32_t withheld_bit = 0x1000;
constexpr int32_t ready_bit = 0x20;
constexpr int32_t load_bit = 0x80;
constexpr int32_t velocity_split = 0x30000;
constexpr int32_t radius_slow = 0x0a;
constexpr int32_t radius_fast = 0x0f;
constexpr int32_t radius_floor = 0x50;
constexpr int32_t close_bias = 0x190;
constexpr int32_t close_shift = 17;
constexpr int32_t arrival_close = 0x10;
constexpr int32_t arrival_pull = 0x80;
constexpr int32_t transport_min = 0x10;
constexpr int32_t seek_gap = 0x22;
constexpr int32_t div3_magic = static_cast<int32_t>(0x55555556);
constexpr int pad_slots = 4;
constexpr int child_cap = 6;
constexpr int approach_limit = 4;
constexpr int hover_limit = 0x0f;
constexpr int pickup_limit = 6;
constexpr int phase_landing_last = 3;
constexpr int phase_pickup_last = 4;
constexpr int stage_step = 5;
constexpr uint32_t caller_hold = 0x700;
constexpr uint32_t caller_abort = 8;

static_assert(landing_unit_stride == sizeof(KingdomsUnit));

[[noreturn]] void missing(const char* name) noexcept {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (fn == nullptr)
        missing(name);
    return fn;
}

int32_t wrap_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

int32_t held_altitude(const KingdomsUnit& unit) noexcept {
    int32_t value = 0;
    std::memcpy(&value, unit.block_after_sight, sizeof value);
    return value;
}

int8_t order_stage(const KingdomsUnit& unit) noexcept {
    return unit.stage;
}

uint32_t occupy_word(const KingdomsUnit& unit) noexcept {
    return unit.occupy_follow;
}

bool zero_or_unordered(float value) noexcept {
    return !(value < 0.f) && !(value > 0.f);
}

int32_t map_limit(int32_t screen_div) noexcept {
    const uint32_t sum = static_cast<uint32_t>(screen_div) + static_cast<uint32_t>(map_margin);
    return static_cast<int32_t>(sum << 16);
}

int32_t clamp_axis(int32_t value, int32_t screen_div) noexcept {
    if (value < map_edge)
        return map_edge;
    const int32_t limit = map_limit(screen_div);
    if (value > limit)
        return limit;
    return value;
}

int32_t square_high(int32_t value) noexcept {
    const int64_t product = static_cast<int64_t>(value) * value;
    return static_cast<int32_t>(static_cast<uint64_t>(product) >> 32);
}

int32_t high_of(int32_t dx, int32_t dy, int32_t dz) noexcept {
    uint32_t sum = static_cast<uint32_t>(square_high(dx));
    sum += static_cast<uint32_t>(square_high(dz));
    sum += static_cast<uint32_t>(square_high(dy));
    return static_cast<int32_t>(sum);
}

int32_t high_horizontal(int32_t dx, int32_t dz) noexcept {
    const uint32_t sum =
        static_cast<uint32_t>(square_high(dx)) + static_cast<uint32_t>(square_high(dz));
    return static_cast<int32_t>(sum);
}

int32_t transport_square(uint16_t distance) noexcept {
    const uint32_t wide = distance;
    return static_cast<int32_t>(wide * wide);
}

int32_t divide_by_three(int32_t value) noexcept {
    const int64_t product = static_cast<int64_t>(value) * div3_magic;
    const int32_t high = static_cast<int32_t>(static_cast<uint64_t>(product) >> 32);
    const uint32_t adjust = static_cast<uint32_t>(high) >> 31;
    return high + static_cast<int32_t>(adjust);
}

int32_t trunc_length(int32_t dx, int32_t dz) noexcept {
    const long double x = static_cast<long double>(dx);
    const long double z = static_cast<long double>(dz);
    const long double length = std::sqrt(x * x + z * z);
    return static_cast<int32_t>(length);
}

int32_t shifted(int32_t value, int bits) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(value) << bits);
}

LandingPos unit_pos(const KingdomsUnit& unit) noexcept {
    return LandingPos{unit.pos_x, unit.pos_y, unit.pos_z};
}

LandingPos order_goal(const LandingOrder& order) noexcept {
    return LandingPos{order.goal_x, order.goal_y, order.goal_z};
}

const KingdomsUnitDef& definition_of(const KingdomsUnit& unit, const LandingHooks& hooks) {
    const KingdomsUnitDef* def = need(hooks.definition_of, "definition_of")(unit);
    if (def == nullptr)
        missing("unit definition");
    return *def;
}

KingdomsUnit& unit_of(uint32_t ref, const LandingHooks& hooks) {
    KingdomsUnit* unit = need(hooks.unit_at, "unit_at")(ref);
    if (unit == nullptr)
        missing("unit");
    return *unit;
}

KingdomsPlayer& player_of(uint32_t ref, const LandingHooks& hooks) {
    KingdomsPlayer* seat = need(hooks.player_at, "player_at")(ref);
    if (seat == nullptr)
        missing("seat");
    return *seat;
}

uint32_t ref_of(const KingdomsUnit& unit, const LandingHooks& hooks) {
    return need(hooks.ref_of, "ref_of")(unit);
}

bool alive_unit(const KingdomsUnit& unit) noexcept {
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
}

bool withheld_unit(const KingdomsUnit& unit) noexcept {
    return (unit.flags & withheld_bit) != 0;
}

LandingOrder& take_piece(LandingStores& stores) {
    for (int slot = 0; slot < landing_piece_slots; ++slot) {
        if (!stores.piece_live[slot]) {
            stores.pieces[slot] = {};
            stores.piece_live[slot] = true;
            return stores.pieces[slot];
        }
    }
    missing("list full: order pieces");
}

AirGoal& take_goal(LandingStores& stores) {
    for (int slot = 0; slot < landing_goal_slots; ++slot) {
        if (!stores.goal_live[slot]) {
            stores.goals[slot] = {};
            stores.goal_live[slot] = true;
            return stores.goals[slot];
        }
    }
    missing("list full: air goals");
}

void release_piece(LandingStores& stores, LandingOrder* piece) {
    if (piece == nullptr)
        return;
    for (int slot = 0; slot < landing_piece_slots; ++slot) {
        if (&stores.pieces[slot] == piece) {
            stores.piece_live[slot] = false;
            return;
        }
    }
    missing("order piece");
}

void drop_piece(LandingStores& stores, LandingOrder* piece, const LandingHooks& hooks) {
    if (piece == nullptr)
        return;
    need(hooks.drop_piece, "drop_piece")(*piece);
    release_piece(stores, piece);
}

void wait_order(LandingOrder& order, int32_t delay, const LandingHooks& hooks) {
    need(hooks.wait_order, "wait_order")(order, delay);
}

void queue_order(KingdomsUnit& unit, LandingOrder& piece, const LandingHooks& hooks) {
    need(hooks.queue_order, "queue_order")(unit, piece);
}

LandingOrder&
build_piece(const LandingDraft& draft, LandingStores& stores, const LandingHooks& hooks) {
    LandingOrder& piece = take_piece(stores);
    LandingOrder* built = need(hooks.build_order, "build_order")(piece, draft);
    if (built == nullptr)
        missing("order piece");
    return *built;
}

LandingDraft named_draft(const char* name, const LandingHooks& hooks) {
    LandingDraft draft{};
    draft.script_id = need(hooks.script_id_of, "script_id_of")(name);
    return draft;
}

int32_t step_seed(const KingdomsUnit& unit, const LandingHooks& hooks) {
    const int32_t roll = need(hooks.minstd, "minstd")(15);
    return shifted(roll + static_cast<int32_t>(unit.footprint_x), 4);
}

bool queue_step_out(
    KingdomsUnit& unit, LandingOrder& order, LandingStores& stores, const LandingHooks& hooks
) {
    LandingDraft draft = named_draft("VTOL_StepOut", hooks);
    draft.approach = step_seed(unit, hooks);
    LandingOrder& piece = build_piece(draft, stores, hooks);
    if (piece.script_id == 0) {
        drop_piece(stores, &piece, hooks);
        return false;
    }
    queue_order(unit, piece, hooks);
    order.phase = 1;
    wait_order(order, 1, hooks);
    return true;
}

void attach_goal(LandingOrder& order, AirGoal* goal, int32_t radius, const LandingHooks& hooks) {
    need(hooks.set_arrival, "set_arrival")(goal, radius);
    need(hooks.replace_goal, "replace_goal")(order, goal);
}

AirGoal* goal_at(
    LandingOrder& order,
    const LandingPos& position,
    LandingStores& stores,
    const LandingHooks& hooks
) {
    AirGoal& goal = take_goal(stores);
    return need(hooks.init_goal_at_point, "init_goal_at_point")(goal, order, position);
}

int32_t pull_inside(
    KingdomsUnit& unit,
    LandingOrder& order,
    const KingdomsGame& game,
    LandingStores& stores,
    const LandingHooks& hooks
) {
    if (held_altitude(unit) != game.altitude_limit)
        return 0;
    const LandingPos origin = unit_pos(unit);
    LandingPos clamped = origin;
    clamped.x = clamp_axis(origin.x, game.screen_div_x);
    clamped.z = clamp_axis(origin.z, game.screen_div_y);
    const uint16_t heading =
        static_cast<uint16_t>(need(hooks.heading_between, "heading_between")(origin, clamped));
    const LandingPos sum{
        wrap_add(origin.x, -oa::base::game_math::sine_scaled(heading, pull_reach)),
        origin.y,
        wrap_add(origin.z, -oa::base::game_math::cosine_scaled(heading, pull_reach))
    };
    AirGoal* goal = goal_at(order, sum, stores, hooks);
    order.flags |= hold_bits;
    attach_goal(order, goal, arrival_pull, hooks);
    return 2;
}

int32_t roll_radius(int32_t base, const LandingHooks& hooks) {
    const int32_t roll = need(hooks.minstd, "minstd")(10);
    return shifted(roll + base, 4);
}

int32_t orbit_radius(int32_t third, int32_t base, const LandingHooks& hooks) {
    int32_t radius = roll_radius(base, hooks);
    if (third >= radius)
        radius = roll_radius(base, hooks);
    else
        radius = third;
    if (radius < radius_floor)
        return radius_floor;
    radius = roll_radius(base, hooks);
    if (third < radius)
        return third;
    return roll_radius(base, hooks);
}

void write_marks(LandingOrder& piece, const KingdomsUnit& unit) noexcept {
    piece.mark_x = static_cast<int16_t>(static_cast<uint32_t>(unit.pos_x) >> 16);
    piece.mark_z = static_cast<int16_t>(static_cast<uint32_t>(unit.pos_z) >> 16);
}

struct VisitList {
    uint32_t refs[landing_visit_slots]{};
    int count = 0;
};

void keep_visit(void* context, uint32_t unit_ref) {
    auto* list = static_cast<VisitList*>(context);
    if (list->count == landing_visit_slots)
        missing("list full: visited units");
    list->refs[list->count++] = unit_ref;
}

bool keep_visited(const KingdomsUnit& picked) noexcept {
    if (!alive_unit(picked) || withheld_unit(picked))
        return false;
    if (!zero_or_unordered(picked.build_remaining))
        return false;
    return (picked.flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0;
}

LandingPos offset_point(const KingdomsUnit& unit, int32_t magnitude) noexcept {
    const uint16_t heading = unit.heading;
    return LandingPos{
        wrap_add(unit.pos_x, -oa::base::game_math::sine_scaled(heading, magnitude)),
        unit.pos_y,
        wrap_add(unit.pos_z, -oa::base::game_math::cosine_scaled(heading, magnitude))
    };
}

int32_t close_magnitude(uint16_t distance) noexcept {
    return static_cast<int32_t>(
        (static_cast<uint32_t>(distance) + static_cast<uint32_t>(close_bias)) << close_shift
    );
}

uint32_t pack_cells(int32_t x, int32_t z) noexcept {
    const uint16_t cell_x = static_cast<uint16_t>(static_cast<uint32_t>(x) >> 20);
    const uint16_t cell_z = static_cast<uint16_t>(static_cast<uint32_t>(z) >> 20);
    return static_cast<uint32_t>(cell_x) | (static_cast<uint32_t>(cell_z) << 16);
}

int32_t scaled_children(KingdomsUnit& unit, const KingdomsUnit& child, const LandingHooks& hooks) {
    const KingdomsUnitDef& def = definition_of(child, hooks);
    const long double width = static_cast<long double>(def.footprint_z);
    const long double depth = static_cast<long double>(def.footprint_x);
    const long double length = std::sqrt(width * width + depth * depth) * 16.0L;
    const int32_t half = static_cast<int32_t>(length) / 2;
    int32_t count = need(hooks.count_children, "count_children")(unit);
    if (count > child_cap)
        count = child_cap;
    else
        count = hooks.count_children(unit);
    return static_cast<int32_t>(static_cast<uint32_t>(count) * static_cast<uint32_t>(half));
}

} // namespace

int32_t sim_order_vtol_follow(
    KingdomsUnit& unit,
    LandingOrder& order,
    uint32_t events,
    const KingdomsGame& game,
    LandingStores& stores,
    const LandingHooks& hooks
) {
    const int32_t pulled = pull_inside(unit, order, game, stores, hooks);
    if (pulled != 0)
        return pulled;
    if (order.phase != 0 && order_stage(unit) >= stage_step) {
        if (!queue_step_out(unit, order, stores, hooks))
            return 8;
        return 2;
    }
    if (need(hooks.within_span, "within_span")(3, 1, unit) != 0) {
        LandingPos slot{};
        LandingPos* got = need(hooks.span_point, "span_point")(slot, 1, 0, unit);
        if (got == nullptr)
            missing("span point");
        const LandingPos goal = order_goal(order);
        const LandingPos at = unit_pos(unit);
        const int32_t slot_sum = high_of(goal.x - got->x, goal.y - got->y, goal.z - got->z);
        const int32_t here_sum = high_of(goal.x - at.x, goal.y - at.y, goal.z - at.z);
        if (slot_sum > here_sum) {
            if ((order.script_flags & far_bit) != 0 && need(hooks.minstd, "minstd")(4) == 0) {
                need(hooks.release_formation, "release_formation")(unit);
                need(hooks.drop_order_pieces, "drop_order_pieces")(unit, 0);
                return 2;
            }
            order.script_flags |= far_bit;
        }
        LandingDraft draft = named_draft("VTOL_Move_Formation", hooks);
        draft.span = -2;
        LandingOrder& piece = build_piece(draft, stores, hooks);
        if (piece.script_id == 0) {
            drop_piece(stores, &piece, hooks);
            return 7;
        }
        queue_order(unit, piece, hooks);
        return 0;
    }
    if (need(hooks.within_span, "within_span")(4, 0, unit) != 0) {
        LandingDraft draft = named_draft("VTOL_Move_Formation", hooks);
        draft.span = 4;
        LandingOrder& piece = build_piece(draft, stores, hooks);
        if (piece.script_id == 0) {
            drop_piece(stores, &piece, hooks);
            return 7;
        }
        queue_order(unit, piece, hooks);
        return 0;
    }
    if ((order.script_flags & far_bit) != 0 && need(hooks.minstd, "minstd")(10) == 0)
        order.script_flags &= ~static_cast<uint32_t>(far_bit);
    if (order.phase == 0) {
        if (unit.motion == 0)
            return 7;
        if ((definition_of(unit, hooks).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
            return 7;
        need(hooks.prepare_piece, "prepare_piece")(unit, order);
        need(hooks.begin_flight, "begin_flight")(unit, order, 0, 0);
        order.move_state &= ~static_cast<uint32_t>(hold_bits);
        need(hooks.signal_weapons, "signal_weapons")(unit, 3);
        return 1;
    }
    if (order.phase == 1) {
        const LandingPos goal = order_goal(order);
        const LandingPos at = unit_pos(unit);
        const uint32_t heading = need(hooks.heading_between, "heading_between")(at, goal);
        const int32_t length = trunc_length(at.x - goal.x, at.z - goal.z);
        const int16_t high = static_cast<int16_t>(static_cast<uint32_t>(length) >> 16);
        int32_t lateral = shifted(need(hooks.minstd, "minstd")(5) + 8, 4);
        int32_t radial = shifted(need(hooks.minstd, "minstd")(5), 4);
        if (radial + lateral > 3 * static_cast<int32_t>(high)) {
            lateral = 0;
            radial = 0;
        }
        const int32_t radial_mag = shifted(radial, 16);
        const int32_t lateral_mag = shifted(lateral, 16);
        const auto angle = static_cast<uint16_t>(need(hooks.minstd, "minstd")(0x10000));
        const int32_t spin_x = -oa::base::game_math::sine_scaled(angle, radial_mag);
        const int32_t spin_z = -oa::base::game_math::cosine_scaled(angle, radial_mag);
        const auto face = static_cast<uint16_t>(heading);
        const int32_t face_x = -oa::base::game_math::sine_scaled(face, lateral_mag);
        const int32_t face_z = -oa::base::game_math::cosine_scaled(face, lateral_mag);
        const LandingPos point{
            wrap_add(wrap_add(goal.x, face_x), spin_x),
            goal.y,
            wrap_add(wrap_add(goal.z, face_z), spin_z)
        };
        AirGoal* goal_piece = goal_at(order, point, stores, hooks);
        const KingdomsUnitDef& def = definition_of(unit, hooks);
        const int32_t base = def.max_velocity > velocity_split ? radius_fast : radius_slow;
        const int32_t third = divide_by_three(high);
        const int32_t radius = orbit_radius(third, base, hooks);
        attach_goal(order, goal_piece, radius, hooks);
        wait_order(order, 1, hooks);
        return 1;
    }
    if (order.phase != 2)
        return 7;
    if ((events & caller_hold) != 0) {
        order.phase = 1;
        return 6;
    }
    const uint32_t subject = need(hooks.chosen_subject, "chosen_subject")(unit);
    if (subject != 0 && need(hooks.queue_chosen, "queue_chosen")(unit, subject, 0, 0, 1, 1) != 0) {
        order.flags = 0;
        return 3;
    }
    const KingdomsUnitDef& def = definition_of(unit, hooks);
    const bool builder = (def.capability_flags & OA_KINGDOMS_CAP_BUILDER) != 0 ||
                         (def.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) != 0;
    if (builder) {
        KingdomsPlayer& seat = player_of(unit.seat, hooks);
        const int32_t sight = shifted(def.sight_distance, 16);
        const uint8_t mark = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(&order) >> 24);
        VisitList visited{};
        need(hooks.visit_area, "visit_area")(
            unit, seat, unit_pos(unit), sight, mark, keep_visit, &visited
        );
        if (visited.count != 0) {
            const int32_t index = need(hooks.minstd, "minstd")(visited.count);
            KingdomsUnit* picked = &unit_of(visited.refs[index], hooks);
            if (seat.occupied != 0 && seat.status == 2 && !keep_visited(*picked))
                picked = &unit;
            KingdomsPlayer& picked_seat = player_of(picked->seat, hooks);
            if (seat.allied[picked_seat.index] != 0) {
                char buffer[8] = {};
                const char* script =
                    need(hooks.choose_script, "choose_script")(buffer, 8, unit, *picked, 0, 0);
                if (script == nullptr)
                    missing("choose script");
                if (script[0] != 0) {
                    LandingDraft draft{};
                    draft.script_id = static_cast<uint8_t>(script[0]);
                    draft.subject = ref_of(*picked, hooks);
                    draft.span = def.sight_distance;
                    LandingOrder& piece = build_piece(draft, stores, hooks);
                    if (piece.script_id != 0) {
                        write_marks(piece, unit);
                        queue_order(unit, piece, hooks);
                        order.flags = 0;
                        order.phase = 1;
                        return 3;
                    }
                    drop_piece(stores, &piece, hooks);
                    return 8;
                }
            }
        }
    }
    const int32_t delay = need(hooks.minstd, "minstd")(10) + 5;
    wait_order(order, delay, hooks);
    order.flags |= hold_bits;
    return 2;
}

int32_t sim_order_vtol_landing(
    KingdomsUnit& unit,
    LandingOrder& order,
    uint32_t events,
    const KingdomsGame& game,
    LandingStores& stores,
    const LandingHooks& hooks
) {
    const auto refuse = [&]() -> int32_t {
        need(hooks.send_chat, "send_chat")(unit, "UNITCHATTER_TRANSPORTFAILED");
        return 8;
    };
    if (order.carried_ref == 0)
        return refuse();
    KingdomsUnit& cargo = unit_of(order.carried_ref, hooks);
    if (!alive_unit(cargo) || withheld_unit(cargo) || (events & caller_abort) != 0)
        return refuse();
    const int32_t sea = static_cast<int32_t>(static_cast<uint32_t>(game.sea_level) << 16);
    const int32_t height = definition_of(cargo, hooks).extent_or_model + cargo.pos_y;
    if (height <= sea)
        return refuse();
    {
        const int32_t pulled = pull_inside(unit, order, game, stores, hooks);
        if (pulled != 0)
            return pulled;
        const uint32_t self = ref_of(unit, hooks);
        if (cargo.carrier == self)
            return 5;
        if (cargo.carrier != 0)
            return 8;
        const uint8_t seek_id = need(hooks.script_id_of, "script_id_of")("Move_Seek_Pickup");
        if (cargo.node_list == 0)
            return 8;
        const LandingNode* node = need(hooks.node_at, "node_at")(cargo.node_list);
        if (node == nullptr || node->script_id != seek_id || node->owner_ref != self)
            return 8;
        if (need(hooks.can_carry, "can_carry")(unit, cargo) == 0) {
            need(hooks.send_chat, "send_chat")(unit, "UNITCHATTER_CANNOTTRANSPORTTARGET");
            return 8;
        }
        if (order.phase > phase_landing_last)
            return 7;
        if (order.phase == 0) {
            if (unit.motion == 0)
                return 7;
            const KingdomsUnitDef& def = definition_of(unit, hooks);
            if ((def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
                return 7;
            if (def.transport_distance < transport_min)
                return 8;
            need(hooks.begin_flight, "begin_flight")(unit, order, 0, 0);
            wait_order(order, 1, hooks);
            return 1;
        }
        if (order.phase == 1) {
            if (order_stage(unit) >= stage_step) {
                if (!queue_step_out(unit, order, stores, hooks))
                    return 8;
                return 2;
            }
            const KingdomsUnitDef& def = definition_of(unit, hooks);
            const int32_t apart =
                high_horizontal(unit.pos_x - cargo.pos_x, unit.pos_z - cargo.pos_z);
            if (apart > transport_square(def.transport_distance)) {
                uint32_t refs[landing_candidate_slots]{};
                int count = 0;
                KingdomsPlayer& seat = player_of(unit.seat, hooks);
                uint32_t addr = seat.units_begin;
                if (addr <= seat.units_end) {
                    for (;;) {
                        KingdomsUnit& candidate = unit_of(addr, hooks);
                        const bool self_row = addr == self;
                        bool take = alive_unit(candidate) && !withheld_unit(candidate) &&
                                    !self_row && candidate.node_list != 0;
                        if (take) {
                            const LandingNode* row =
                                need(hooks.node_at, "node_at")(candidate.node_list);
                            take = row != nullptr && row->script_id == seek_id &&
                                   row->owner_ref == self &&
                                   need(hooks.can_carry, "can_carry")(unit, candidate) != 0;
                        }
                        if (take) {
                            const int32_t gap = high_horizontal(
                                candidate.pos_x - unit.pos_x, candidate.pos_z - unit.pos_z
                            );
                            if (gap <=
                                transport_square(definition_of(unit, hooks).transport_distance)) {
                                if (count == landing_candidate_slots)
                                    missing("list full: landing candidates");
                                refs[count++] = addr;
                            }
                        }
                        addr += landing_unit_stride;
                        if (addr > player_of(unit.seat, hooks).units_end)
                            break;
                    }
                }
                if (count != 0) {
                    const int32_t index = need(hooks.minstd, "minstd")(count);
                    LandingDraft draft = named_draft("VTOL_PICKUP", hooks);
                    draft.subject = refs[index];
                    LandingOrder& piece = build_piece(draft, stores, hooks);
                    if (piece.script_id != 0) {
                        queue_order(unit, piece, hooks);
                        return 0;
                    }
                }
                order.flags = seek_mark;
                AirGoal& sought = take_goal(stores);
                AirGoal* goal =
                    need(hooks.init_goal_seek, "init_goal_seek")(sought, order, order.carried_ref);
                const int32_t radius =
                    static_cast<int32_t>(definition_of(unit, hooks).transport_distance) - 1;
                attach_goal(order, goal, radius, hooks);
                order.flags |= static_cast<uint32_t>(seek_bits);
                wait_order(order, need(hooks.minstd, "minstd")(6) + 6, hooks);
                return 2;
            }
            cargo.dirty_bits |= load_bit;
            const LandingPos point = offset_point(unit, close_magnitude(def.transport_distance));
            AirGoal* goal = goal_at(order, point, stores, hooks);
            attach_goal(order, goal, arrival_close, hooks);
            wait_order(order, 1, hooks);
            order.approach = 0;
            order.hover = 0;
            return 1;
        }
        if (order.phase == 2) {
            if (order.approach >= approach_limit)
                return 8;
            const int32_t word = need(hooks.motion_word, "motion_word")(cargo.motion);
            if (word > 0) {
                order.approach += 1;
                order.hover = 0;
                wait_order(order, 6, hooks);
                return 2;
            }
            if (order.hover >= hover_limit)
                return 1;
            if (order.hover == 0) {
                const LandingPos cargo_pos = unit_pos(cargo);
                need(hooks.signal_cob, "signal_cob")("load", 4, cargo_pos);
                need(hooks.spawn_effect, "spawn_effect")(cargo_pos, game.fx_mindspin);
                need(hooks.spawn_effect, "spawn_effect")(unit_pos(unit), game.fx_transswirl);
            }
            order.hover += 1;
            wait_order(order, 1, hooks);
            return 2;
        }
        if (cargo.carrier != 0)
            return 8;
        need(hooks.send_carry_link, "send_carry_link")(order.carried_ref, self, -1, 0, 1);
        return 5;
    }
}

int32_t sim_order_vtol_pickup(
    KingdomsUnit& unit,
    LandingOrder& order,
    uint32_t events,
    const KingdomsGame& game,
    LandingStores& stores,
    const LandingHooks& hooks
) {
    (void)events;
    const int32_t pulled = pull_inside(unit, order, game, stores, hooks);
    if (pulled != 0)
        return pulled;
    const KingdomsUnitDef& def = definition_of(unit, hooks);
    if ((def.capability_flags & OA_KINGDOMS_CAP_CAN_TRANSPORT) == 0)
        return 7;
    if (unit.chain == 0)
        return 5;
    if (order.phase > phase_pickup_last)
        return 7;
    if (order.phase == 0) {
        if (unit.motion == 0)
            return 7;
        if ((def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
            return 7;
        order.approach = 0;
        order.hover = 0;
        need(hooks.begin_flight, "begin_flight")(unit, order, 0, 0);
        wait_order(order, 1, hooks);
        return 1;
    }
    if (order.phase == 1) {
        if (order_stage(unit) >= stage_step) {
            if (!queue_step_out(unit, order, stores, hooks))
                return 8;
            return 2;
        }
        need(hooks.rebind_subject, "rebind_subject")(order, unit.chain);
        if (order.carried_ref == 0)
            return 5;
        KingdomsUnit& cargo = unit_of(order.carried_ref, hooks);
        if (!alive_unit(cargo) || withheld_unit(cargo)) {
            wait_order(order, 1, hooks);
            return 0;
        }
        const LandingPos goal = order_goal(order);
        const int32_t apart = high_horizontal(unit.pos_x - goal.x, unit.pos_z - goal.z);
        if (apart > transport_square(def.transport_distance)) {
            AirGoal* built = goal_at(order, goal, stores, hooks);
            const int32_t radius = static_cast<int32_t>(def.transport_distance) - seek_gap;
            attach_goal(order, built, radius, hooks);
            order.flags = hold_bits;
            wait_order(order, need(hooks.minstd, "minstd")(6) + 6, hooks);
            return 2;
        }
        const LandingPos point = offset_point(unit, close_magnitude(def.transport_distance));
        AirGoal* built = goal_at(order, point, stores, hooks);
        attach_goal(order, built, arrival_close, hooks);
        order.approach += 1;
        wait_order(order, 1, hooks);
        return 1;
    }
    if (order.phase == 2) {
        if (order.carried_ref == 0) {
            wait_order(order, 1, hooks);
            return 0;
        }
        KingdomsUnit& cargo = unit_of(order.carried_ref, hooks);
        if (!alive_unit(cargo) || withheld_unit(cargo) || cargo.carrier != ref_of(unit, hooks)) {
            wait_order(order, 1, hooks);
            return 0;
        }
        const uint32_t packed = pack_cells(order.goal_x, order.goal_z);
        if (need(hooks.test_cells, "test_cells")(cargo.def, cargo.slot_index, packed, 1, 0) != 0) {
            if (order.hover >= hover_limit) {
                order.phase = 4;
                return 4;
            }
            if (order.hover == 0) {
                const LandingPos goal = order_goal(order);
                need(hooks.signal_cob, "signal_cob")("unload", 4, goal);
                need(hooks.spawn_effect, "spawn_effect")(goal, game.fx_mindspin);
                need(hooks.spawn_effect, "spawn_effect")(unit_pos(unit), game.fx_transswirl);
            }
            order.hover += 1;
            wait_order(order, 1, hooks);
            return 2;
        }
        if (need(hooks.test_cells, "test_cells")(cargo.def, cargo.slot_index, packed, 1, 1) != 0) {
            wait_order(order, 1, hooks);
            return 1;
        }
        need(hooks.send_chat, "send_chat")(unit, "UNITCHATTER_TARGETBLOCKED");
        return 8;
    }
    if (order.phase == 3) {
        if (order.approach >= pickup_limit)
            return 9;
        order.hover = 0;
        wait_order(order, 10, hooks);
        order.phase = 1;
        return 4;
    }
    int ready = 0;
    if (alive_unit(unit) && !withheld_unit(unit) && (unit.flags & ready_bit) != 0 &&
        zero_or_unordered(unit.build_remaining) && occupy_word(unit) == 0) {
        if (unit.carrier == 0)
            ready = 1;
        else if ((unit_of(unit.carrier, hooks).flags & OA_KINGDOMS_UNIT_AIRBASE) != 0)
            ready = 1;
    }
    const uint32_t ready_mark = ready == 0 ? 1u : 0u;
    const LandingPos goal = order_goal(order);
    need(hooks.send_position, "send_position")(order.carried_ref, goal);
    need(hooks.send_carry_link, "send_carry_link")(order.carried_ref, 0, -1, 1, 1);
    if (unit_of(order.carried_ref, hooks).carrier == ref_of(unit, hooks))
        return 7;
    int32_t delay =
        shifted(need(hooks.minstd, "minstd")(3) + need(hooks.minstd, "minstd")(3) + 1, 4);
    if (unit.chain != 0) {
        KingdomsUnit& child = unit_of(unit.chain, hooks);
        if (alive_unit(child) && !withheld_unit(child))
            delay += scaled_children(unit, child, hooks);
    }
    ParkDraft park{};
    park.script_id = need(hooks.script_id_of, "script_id_of")("PARK");
    park.marker = 1;
    park.carried = order.carried_ref;
    park.delay = delay;
    park.ready_mark = ready_mark;
    need(hooks.build_park, "build_park")(park);
    wait_order(order, 1, hooks);
    return 0;
}

int32_t sim_query_landing_pad(KingdomsUnit& unit, int32_t piece, const LandingHooks& hooks) {
    if (piece != -1 && need(hooks.chain_misses_mark, "chain_misses_mark")(unit, piece) != 0)
        return piece;
    int32_t pads[pad_slots];
    for (int slot = 0; slot < pad_slots; ++slot)
        pads[slot] = -1;
    need(hooks.query_pads, "query_pads")(unit.script, "QueryLandingPad", pads, pad_slots);
    for (int slot = 0; slot < pad_slots; ++slot) {
        if (pads[slot] != -1 &&
            need(hooks.chain_misses_mark, "chain_misses_mark")(unit, pads[slot]) != 0)
            return pads[slot];
    }
    return -1;
}

} // namespace oa::kingdoms::sim::orders
