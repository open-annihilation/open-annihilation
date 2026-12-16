// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL reclaim, mobile build, the piece extent, and the build footprint.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/game_math/extended.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::orders {
namespace {

namespace game_math = oa::base::game_math;

using game_math::Extended;
using game_math::Precision;

constexpr uint32_t k_unit_held = 0x1000u;
/// Unit flag a builder must have before a mobile build is issued.
constexpr uint32_t k_unit_can_build = 0x10u;
/// Unit flags that keep a mobile build in its stay state.
constexpr uint32_t k_unit_stay_bits = 0xcu;
/// Order bit that ends a mobile build while it is turning to the target.
constexpr uint32_t k_order_bit_remove = 0x200u;
/// Order bit that cancels a mobile build.
constexpr uint32_t k_order_cancel = 2u;
/// Order bit that means the mobile build has lost its target.
constexpr uint32_t k_order_target_lost = 8u;
/// Order bits that stop an area reclaim.
constexpr uint32_t k_order_area_stop = 0x28u;
constexpr uint32_t k_class_mask = 0x3u;
constexpr uint32_t k_activity_search = 0x4u;
constexpr uint16_t k_motion_road = 0x800u;
constexpr uint16_t k_motion_water = 0x1000u;
constexpr uint32_t k_pieces_move = 0x700u;
constexpr uint32_t k_pieces_hover = 0x28u;
constexpr uint32_t k_pieces_low = 0x0au;
constexpr uint32_t k_mark_far = 0x08000000u;
constexpr uint32_t k_mark_keep = 0x01000000u;
constexpr uint32_t k_mark_drop = 0x04000000u;
constexpr uint32_t k_mark_clear = 0xf7ffffffu;
constexpr uint32_t k_goal_bytes = 0x36;
constexpr uint32_t k_area_goal_bytes = 0x2c;
constexpr int32_t k_goal_limit_reclaim = 0x40;
constexpr int32_t k_goal_limit_hover = 0x10;
constexpr int32_t k_goal_limit_climb = 0x80;
constexpr int32_t k_floor = 0x00c00000;
constexpr uint32_t k_screen_bias = 0xff40u;
constexpr int32_t k_climb_radius = 0x3200000;
constexpr int32_t k_scatter_radius = 0x200000;
constexpr int32_t k_heading_step = 0x2000;
constexpr int32_t k_heading_wide = 0x4000;
constexpr int32_t k_heading_narrow = 0x5555;
constexpr int32_t k_heading_jitter = 0x2492;
constexpr int32_t k_scale_cccc = 0xcccc;
constexpr int32_t k_scale_half = 0x8000;
constexpr int32_t k_shift = 16;
constexpr int32_t k_cell_bias = 0x80000;
constexpr int32_t k_cell_shift = 19;
constexpr int32_t k_cell_store = 20;
constexpr uint32_t k_command_bit7 = 0x80u;
constexpr int32_t k_bit7_shift = 7;
constexpr uint32_t k_command_high = 0x100u;
constexpr int32_t k_priority_mask = 0x98967f;
constexpr int32_t k_priority_high = 0x989680;
constexpr int32_t k_wait_formation = 0x64;
constexpr int32_t k_extra_and = 2;
constexpr int32_t k_fill_tail = -4;
/// Phase below this hovers. Phase equal to this uses the wide heading.
constexpr int32_t k_phase_hover = 4;
/// Bound of the roll that leaves a phase at or above the hover gate.
constexpr int32_t k_phase_roll = 4;
/// A wait below this is replaced by a short roll.
constexpr int32_t k_wait_least = 10;
/// Bound of the roll that replaces a short wait.
constexpr int32_t k_wait_short_bound = 10;
constexpr int32_t k_wait_add = 5;
constexpr int32_t k_wait_bump = 3;
constexpr int32_t k_wait_times = 25;
constexpr int32_t k_wait_shift = 18;
constexpr int32_t k_wait_wide = 0x1e;
constexpr int32_t k_roll_bound = 2;
constexpr int32_t k_roll_add = 5;
constexpr int32_t k_roll_and = 0xfb;
constexpr int32_t k_phase_back = 5;
constexpr int32_t k_mark_roll = 0x19;
constexpr int32_t k_fast_bound = 5;
constexpr int32_t k_phase_wide = 6;
constexpr int32_t k_phase_narrow = 3;
constexpr int32_t k_phase_mod = 3;
constexpr int32_t k_coin = 2;
constexpr int32_t k_range_scale = 3;
constexpr int32_t k_trait_shift = 11;
constexpr int32_t k_kind_shift = 2;
constexpr int32_t k_distance_shift = 4;
constexpr int32_t k_script_code = 0xc;
constexpr uint32_t k_select_pair = 0xcu;
constexpr int32_t k_select_shift = 3;
constexpr uint32_t k_low_bit = 1u;
/// Stage at which a mobile build steps out of formation.
constexpr int32_t k_stage_step_out = 8;
/// Bound of each spread draw while a mobile build picks a stand-off.
constexpr int32_t k_spread_bound = 8;
constexpr int32_t k_build_shift = 1;
constexpr int32_t k_park_bound = 3;
constexpr int32_t k_step_bound = 0xf;
constexpr int32_t k_stay_bound = 0x32;
constexpr int32_t k_fixed_one = 1;
constexpr int32_t k_cell_pair = 2;
constexpr int32_t k_slot_first = 0;
constexpr int32_t k_slot_second = 1;
constexpr int32_t k_slot_third = 2;
/// First argument of the span test.
constexpr int32_t k_span_arg = 1;
constexpr int32_t k_span_five = 5;
/// Delay passed to a one-tick sleep.
constexpr uint32_t k_sleep_delay = 1u;
/// Trailing argument of a script step.
constexpr int32_t k_script_arg = 1;
/// Activity value that turns the activity mask on.
constexpr uint32_t k_activity_on = 1u;
constexpr int32_t k_activity_code = 8;
constexpr int32_t k_notify_code = 3;
constexpr int32_t build_priority = 7;
constexpr int32_t build_volume = 0x7f;
constexpr uint64_t k_worker_scale_bits = 0x3fa11110f46efd39ull;
constexpr double k_turn_scale = 1.0 / 65536.0;

constexpr const char* k_make_weapon = "MAKEWEAPON";
constexpr const char* k_make_weapon_1 = "MAKEWEAPON1";
constexpr const char* k_make_weapon_2 = "MAKEWEAPON2";
constexpr const char* k_make_weapon_3 = "MAKEWEAPON3";
constexpr const char* k_build_weapon = "BUILDWEAPON";
constexpr const char* k_add_build = "addbuild";
constexpr const char* k_sub_build = "subbuild";
constexpr const char* k_vtol_mobile = "VTOL_MobileBuild";
constexpr const char* k_mobile = "MOBILEBUILD";
constexpr const char* k_vtol_mobile_upper = "VTOL_MOBILEBUILD";
constexpr const char* k_building = "BUILDINGBUILD";
constexpr const char* k_vtol_help = "VTOL_HelpBuild";
constexpr const char* k_help = "HelpBuild";
constexpr const char* k_formation = "VTOL_Move_Formation";
constexpr const char* k_maybe = "MaybeBuilding";
constexpr const char* k_terminated = "UNITCHATTER_CONSTRUCTIONTERMINATED";
constexpr const char* k_step_out = "VTOL_StepOutNoFormation";
constexpr const char* k_park = "PARK";

[[noreturn]] void missing(const char* name) noexcept {
    std::fprintf(stderr, "missing: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

[[noreturn]] void list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (fn == nullptr)
        not_implemented(name);
    return fn;
}

[[nodiscard]] int32_t draw(uint32_t& random_state, int32_t bound) noexcept {
    return static_cast<int32_t>(
        oa::base::game_math::random_bounded(random_state, static_cast<uint32_t>(bound))
    );
}

[[nodiscard]] int32_t multiply_shift(int32_t left, int32_t right) noexcept {
    const auto product = static_cast<int64_t>(left) * static_cast<int64_t>(right);
    return static_cast<int32_t>(product >> k_shift);
}

[[nodiscard]] int32_t scale_cccc(int32_t value) noexcept {
    const auto product = static_cast<int64_t>(value) * static_cast<int64_t>(k_scale_cccc);
    return static_cast<int32_t>(product >> k_shift);
}

[[nodiscard]] int32_t scale_half(int32_t value) noexcept {
    const auto product = static_cast<int64_t>(value) * static_cast<int64_t>(k_scale_half);
    return static_cast<int32_t>(product >> k_shift);
}

/// The low 32 bits of a value cut toward zero. A root of two squared coordinates stays below 2^32.
[[nodiscard]] int32_t chop_low(Extended value) noexcept {
    if (value.significand == 0 || value.exponent < 0)
        return 0;
    uint32_t low = static_cast<uint32_t>(value.significand >> (63 - value.exponent));
    if (value.negative)
        low = 0u - low;
    return static_cast<int32_t>(low);
}

/// Planar distance. Squares, the sum, and the root are rounded at 53 bits, then chopped.
[[nodiscard]] int32_t planar_length(int32_t dx, int32_t dz) noexcept {
    const Extended east = game_math::multiply(
        game_math::to_extended(dx), game_math::to_extended(dx), Precision::bits_53
    );
    const Extended north = game_math::multiply(
        game_math::to_extended(dz), game_math::to_extended(dz), Precision::bits_53
    );
    const Extended sum = game_math::add(east, north, Precision::bits_53);
    return chop_low(game_math::square_root(sum, Precision::bits_53));
}

/// First position minus second, wrapping at 32 bits.
[[nodiscard]] int32_t difference(int32_t first, int32_t second) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(first) - static_cast<uint32_t>(second));
}

[[nodiscard]] bool zero_or_unordered(float value) noexcept {
    return !(value < 0.f) && !(value > 0.f);
}

[[nodiscard]] const char* find_text(const char* haystack, const char* needle) noexcept {
    if (haystack == nullptr || needle == nullptr)
        missing("name");
    if (needle[0] == '\0')
        return haystack;
    for (const char* at = haystack; *at != '\0'; ++at) {
        const char* left = at;
        const char* right = needle;
        while (*left != '\0' && *right != '\0' && *left == *right) {
            ++left;
            ++right;
        }
        if (*right == '\0')
            return at;
    }
    return nullptr;
}

[[nodiscard]] const KingdomsUnitDef&
definition_of(const KingdomsUnit& unit, const VtolBuildHooks& hooks) {
    const KingdomsUnitDef* definition =
        need(hooks.unit_definition, "unit_definition")(hooks.context, unit);
    if (definition == nullptr)
        missing("unit definition");
    return *definition;
}

[[nodiscard]] uint16_t motion_of(const KingdomsUnit& unit, const VtolBuildHooks& hooks) {
    if (unit.motion == 0)
        missing("motion");
    return need(hooks.motion_word, "motion_word")(hooks.context, unit);
}

[[nodiscard]] KingdomsUnit& target_of(const KingdomsOrder& order, const VtolBuildHooks& hooks) {
    if (order.target == 0)
        missing("unit");
    KingdomsUnit* target = need(hooks.unit_from_ref, "unit_from_ref")(hooks.context, order.target);
    if (target == nullptr)
        missing("unit");
    return *target;
}

[[nodiscard]] KingdomsGame& require_game(OrderQueueEnv& env) {
    if (env.game == nullptr)
        not_implemented("game");
    return *env.game;
}

[[nodiscard]] KingdomsOrder* order_at(const OrderQueueEnv& env, uint32_t slot) {
    if (slot == 0)
        return nullptr;
    if (env.orders == nullptr || env.orders->orders == nullptr || slot >= env.orders->capacity)
        missing("order");
    return env.orders->orders + slot;
}

[[nodiscard]] KingdomsOrder& take_order(OrderQueueEnv& env) noexcept {
    OrderStore* store = env.orders;
    if (store == nullptr || store->orders == nullptr || store->in_use == nullptr ||
        store->capacity == 0)
        list_full("order");
    // Slot zero is reserved. A one-slot store has no candidates.
    const uint32_t slots = store->capacity - 1u;
    for (uint32_t step = 1; step <= slots; ++step) {
        const uint32_t slot = (store->cursor + step - 1u) % slots + 1u;
        if (store->in_use[slot] == 0) {
            store->in_use[slot] = 1;
            store->cursor = slot;
            KingdomsOrder& order = store->orders[slot];
            order = KingdomsOrder{};
            return order;
        }
    }
    list_full("order");
}

/// Gives back an order take_order handed out from the same store.
void free_order(OrderQueueEnv& env, const KingdomsOrder& order) noexcept {
    OrderStore& store = *env.orders;
    const auto slot = static_cast<uint32_t>(&order - store.orders);
    if (store.in_use[slot] == 0)
        missing("order");
    store.in_use[slot] = 0;
}

[[nodiscard]] void* take_goal_bytes(OrderQueueEnv& env, uint32_t bytes) noexcept {
    static_assert(k_goal_bytes <= goal_slot_bytes && k_area_goal_bytes <= goal_slot_bytes);
    GoalStore* store = env.goals;
    if (store == nullptr || store->bytes == nullptr || store->in_use == nullptr ||
        store->slot_count == 0)
        list_full("goal");
    for (uint32_t step = 1; step <= store->slot_count; ++step) {
        const uint32_t slot = (store->cursor + step) % store->slot_count;
        if (store->in_use[slot] == 0) {
            store->in_use[slot] = 1;
            store->cursor = slot;
            uint8_t* storage = store->bytes + static_cast<std::size_t>(slot) * goal_slot_bytes;
            std::memset(storage, 0, bytes);
            return storage;
        }
    }
    list_full("goal");
}

void sleep_order(KingdomsOrder& order, uint32_t delay, const KingdomsGame& game) noexcept {
    sim_sleep_piece(*reinterpret_cast<OrderPiece*>(&order), delay, game);
}

void send_activity(KingdomsUnit& unit, uint32_t value, const OrderQueueEnv& env) {
    if (env.activity_hooks == nullptr)
        not_implemented("activity_hooks");
    net_send_unit_activity(
        unit, static_cast<uint32_t>(k_activity_code), value, *env.activity_hooks
    );
}

[[nodiscard]] uint8_t
choose_script(OrderQueueEnv& env, uint32_t command, KingdomsUnit& unit, const VtolVec3& point) {
    if (env.choice_hooks == nullptr)
        not_implemented("choice_hooks");
    if (env.choice_view == nullptr)
        not_implemented("choice_view");
    const KingdomsGame& match = require_game(env);
    return sim_choose_order_script(
        *env.choice_hooks,
        match,
        *env.choice_view,
        env.assist_mode,
        command,
        unit,
        nullptr,
        &point,
        0
    );
}

/// Builds an order and queues it. A kind that stays zero is destroyed and not queued.
[[nodiscard]] bool queue_built(
    KingdomsUnit& unit,
    uint8_t kind,
    const int32_t* position,
    int32_t count,
    int32_t extra,
    int32_t limit,
    OrderQueueEnv& env
) {
    (void)require_game(env);
    KingdomsOrder& made = take_order(env);
    order_construct(made, kind, nullptr, position, count, extra, limit, 0, 0, 0, 0, 0, 0, env);
    if (made.kind == 0) {
        order_destroy(made, env);
        free_order(env, made);
        return false;
    }
    order_queue_at_head(unit, &made, env);
    return true;
}

[[nodiscard]] int32_t
velocity_extent(const KingdomsUnitDef& definition, uint16_t motion_word) noexcept {
    if ((motion_word & k_motion_road) != 0)
        return multiply_shift(definition.road_multiplier, definition.max_velocity);
    if ((motion_word & k_motion_water) != 0)
        return multiply_shift(definition.water_multiplier, definition.max_velocity);
    return definition.max_velocity;
}

[[nodiscard]] int32_t turn_product(uint16_t rate, int32_t multiplier) noexcept {
    const double product =
        static_cast<double>(rate) * static_cast<double>(multiplier) * k_turn_scale;
    return static_cast<int32_t>(product);
}

[[nodiscard]] int32_t turn_value(const KingdomsUnitDef& definition, uint16_t motion_word) noexcept {
    if ((motion_word & k_motion_road) != 0)
        return turn_product(definition.turn_rate, definition.road_multiplier);
    if ((motion_word & k_motion_water) != 0)
        return turn_product(definition.turn_rate, definition.water_multiplier);
    return definition.turn_rate;
}

[[nodiscard]] int32_t average_toward_zero(int32_t left, int32_t right) noexcept {
    const auto sum =
        static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
    const auto sign = static_cast<uint32_t>(sum >> 31);
    return static_cast<int32_t>(static_cast<uint32_t>(sum) - sign) >> 1;
}

[[nodiscard]] int32_t clamp_corner(int32_t corner0, int32_t corner1, int32_t unit) noexcept {
    if (corner0 > unit)
        return corner0;
    if (corner1 < unit)
        return corner1;
    return unit;
}

[[nodiscard]] int32_t screen_limit(int32_t screen) noexcept {
    return static_cast<int32_t>((static_cast<uint32_t>(screen) + k_screen_bias) << k_shift);
}

void clamp_axis(int32_t& value, int32_t screen) noexcept {
    if (value < k_floor)
        value = k_floor;
    else if (const int32_t limit = screen_limit(screen); value > limit)
        value = limit;
}

[[nodiscard]] int32_t snap_cell(int32_t point, int16_t footprint) noexcept {
    const auto shifted = static_cast<uint32_t>(static_cast<int32_t>(footprint) << k_cell_shift);
    const auto adjusted =
        static_cast<uint32_t>(point) - shifted + static_cast<uint32_t>(k_cell_bias);
    const auto wide = static_cast<int32_t>(adjusted) >> k_cell_store;
    return static_cast<int16_t>(wide);
}

[[nodiscard]] const KingdomsUnitDef&
selected_definition(const KingdomsGame& game, const KingdomsUnitDef* definitions, int32_t count) {
    if (definitions == nullptr || count <= 0 || static_cast<int32_t>(game.order_def) >= count)
        missing("unit definition");
    return definitions[game.order_def];
}

[[nodiscard]] KingdomsPlayer& local_player(KingdomsGame& game) {
    if (game.local_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        missing("seat");
    return game.players[game.local_seat];
}

[[nodiscard]] VtolVec3 unit_point(const KingdomsUnit& unit) noexcept {
    return {unit.pos_x, unit.pos_y, unit.pos_z};
}

[[nodiscard]] VtolVec3 order_point(const KingdomsOrder& order) noexcept {
    return {order.pos_x, order.pos_y, order.pos_z};
}

[[nodiscard]] VtolVec3 corner0_of(const KingdomsOrder& order) noexcept {
    return {order.span_a, order.span_b, order.span_c};
}

[[nodiscard]] VtolVec3 corner1_of(const KingdomsOrder& order) noexcept {
    return {order.span_d, order.span_e, order.span_f};
}

[[nodiscard]] bool corner_present(int32_t x, int32_t z, int32_t y) noexcept {
    return x != 0 || z != 0 || y != 0;
}

[[nodiscard]] uint8_t named_index(const VtolBuildHooks& hooks, const char* name) {
    return need(hooks.find_named_index, "find_named_index")(hooks.context, name);
}

void reissue_mobile(
    KingdomsOrder& order, KingdomsGame& game, OrderQueueEnv& env, const VtolBuildHooks& hooks
) {
    const uint8_t index = named_index(hooks, k_vtol_mobile);
    order_set_kind(order, index, env);
    need(hooks.clear_subject, "clear_subject")(hooks.context, order, 0);
    sleep_order(order, k_sleep_delay, game);
}

void attach_limit(KingdomsOrder& order, void* goal, uint16_t limit, const VtolBuildHooks& hooks) {
    need(hooks.set_goal_limit, "set_goal_limit")(hooks.context, goal, limit);
    need(hooks.attach_goal, "attach_goal")(hooks.context, order, goal);
}

void* goal_from(
    KingdomsOrder& order,
    const VtolVec3& point,
    uint32_t bytes,
    OrderQueueEnv& env,
    const VtolBuildHooks& hooks
) {
    void* storage = take_goal_bytes(env, bytes);
    return need(hooks.init_goal, "init_goal")(hooks.context, storage, order, point);
}

void climb_off_ceiling(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    KingdomsGame& game,
    OrderQueueEnv& env,
    const VtolBuildHooks& hooks
) {
    const VtolVec3 original = unit_point(unit);
    VtolVec3 clamped = original;
    clamp_axis(clamped.x, game.screen_div_x);
    clamp_axis(clamped.z, game.screen_div_y);
    const uint32_t heading =
        need(hooks.heading_between, "heading_between")(hooks.context, original, clamped);
    const auto word = static_cast<uint16_t>(heading);
    const int32_t sine = -oa::base::game_math::sine_scaled(word, k_climb_radius);
    const int32_t cosine = -oa::base::game_math::cosine_scaled(word, k_climb_radius);
    const uint32_t sum_x = static_cast<uint32_t>(original.x) + static_cast<uint32_t>(sine);
    const uint32_t sum_y = static_cast<uint32_t>(original.y);
    const uint32_t sum_z = static_cast<uint32_t>(original.z) + static_cast<uint32_t>(cosine);
    const VtolVec3 placed{
        static_cast<int32_t>(sum_x), static_cast<int32_t>(sum_y), static_cast<int32_t>(sum_z)
    };
    void* goal = goal_from(order, placed, k_goal_bytes, env, hooks);
    need(hooks.set_goal_limit, "set_goal_limit")(
        hooks.context, goal, static_cast<uint16_t>(k_goal_limit_climb)
    );
    order.pieces |= k_pieces_move;
    need(hooks.attach_goal, "attach_goal")(hooks.context, order, goal);
}

void offset_by_heading(
    const KingdomsUnit& unit, uint32_t heading, int32_t magnitude, VtolVec3& out
) noexcept {
    const auto word = static_cast<uint16_t>(heading);
    const int32_t sine = oa::base::game_math::sine_scaled(word, magnitude);
    const int32_t cosine = oa::base::game_math::cosine_scaled(word, magnitude);
    out.x = difference(unit.pos_x, sine);
    out.y = unit.pos_y;
    out.z = difference(unit.pos_z, cosine);
}

[[nodiscard]] int32_t hover_sample(KingdomsOrder& order, uint32_t& random_state) noexcept {
    const int32_t left = draw(random_state, k_step_bound);
    const int32_t right = draw(random_state, k_step_bound);
    const int32_t first = left + right + k_wait_add;
    if (order.extra < first)
        return order.extra;
    const int32_t again_left = draw(random_state, k_step_bound);
    const int32_t again_right = draw(random_state, k_step_bound);
    return again_left + again_right + k_wait_add;
}

[[nodiscard]] int32_t far_sample(KingdomsOrder& order, uint32_t& random_state) noexcept {
    const int32_t first = draw(random_state, k_step_bound) + k_wait_add;
    if (order.extra < first)
        return order.extra;
    return draw(random_state, k_step_bound) + k_wait_add;
}

[[nodiscard]] int32_t hover_scale(int32_t wait) noexcept {
    return static_cast<int32_t>(
        (static_cast<uint32_t>(wait) * static_cast<uint32_t>(k_wait_times))
        << static_cast<uint32_t>(k_wait_shift)
    );
}

/// Road or water scales the speed limit. Neither bit returns the limit itself.
[[nodiscard]] int32_t scaled_speed(const KingdomsUnit& unit, const VtolBuildHooks& hooks) {
    const uint16_t motion = motion_of(unit, hooks);
    if ((motion & k_motion_road) != 0)
        return multiply_shift(definition_of(unit, hooks).road_multiplier, unit.speed_limit);
    if ((motion & k_motion_water) != 0)
        return multiply_shift(definition_of(unit, hooks).water_multiplier, unit.speed_limit);
    return unit.speed_limit;
}

[[nodiscard]] uint32_t heading_wide(const KingdomsUnit& unit, uint32_t& random_state) noexcept {
    const auto base = static_cast<uint16_t>(unit.heading - static_cast<uint16_t>(k_heading_step));
    return static_cast<uint32_t>(draw(random_state, k_heading_wide)) + base;
}

[[nodiscard]] uint32_t heading_back(const KingdomsUnit& unit, uint32_t& random_state) noexcept {
    const auto mixed = static_cast<uint16_t>(
        unit.heading - static_cast<uint16_t>(draw(random_state, k_heading_narrow))
    );
    return static_cast<uint16_t>(mixed - static_cast<uint16_t>(k_heading_step));
}

[[nodiscard]] uint32_t heading_forward(const KingdomsUnit& unit, uint32_t& random_state) noexcept {
    const auto mixed = static_cast<uint16_t>(
        static_cast<uint16_t>(draw(random_state, k_heading_narrow)) + unit.heading
    );
    return static_cast<uint16_t>(mixed + static_cast<uint16_t>(k_heading_step));
}

void finish_hover(
    KingdomsOrder& order,
    void* goal,
    int32_t sample,
    const KingdomsGame& game,
    const VtolBuildHooks& hooks
) {
    need(hooks.attach_goal, "attach_goal")(hooks.context, order, goal);
    order.extra -= sample;
    order.pieces = k_pieces_hover;
    sleep_order(order, static_cast<uint32_t>(sample), game);
}

[[nodiscard]] int32_t roll_phase(uint32_t& random_state, int32_t bound) noexcept {
    return draw(random_state, bound) + 1;
}

void choose_phase(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    KingdomsUnit& target,
    uint32_t& random_state,
    const VtolBuildHooks& hooks
) {
    const uint16_t motion = motion_of(unit, hooks);
    const KingdomsUnitDef& definition = definition_of(unit, hooks);
    const uint16_t target_motion = motion_of(target, hooks);
    const KingdomsUnitDef& target_def = definition_of(target, hooks);
    if (order.count < k_phase_hover) {
        const int32_t scaled = scale_cccc(velocity_extent(definition, motion));
        const int32_t target_extent = velocity_extent(target_def, target_motion);
        if (scaled > target_extent) {
            if (draw(random_state, k_fast_bound) == 0)
                order.count = roll_phase(random_state, k_phase_wide);
            else
                order.count = roll_phase(random_state, k_phase_narrow);
        } else {
            const int32_t mine = scale_cccc(turn_value(definition, motion) & 0xffff);
            const uint16_t turned = motion_of(target, hooks);
            const int32_t theirs = turn_value(target_def, turned) & 0xffff;
            if (mine > theirs) {
                order.count = roll_phase(random_state, k_phase_wide);
                if (order.count % k_phase_mod == 1)
                    order.count = roll_phase(random_state, k_phase_wide);
            } else if (draw(random_state, k_coin) == 0) {
                order.count = roll_phase(random_state, k_phase_wide);
            } else {
                order.count = roll_phase(random_state, k_phase_narrow);
            }
        }
    } else {
        const int32_t rolled = draw(random_state, k_phase_roll);
        if (rolled != 0)
            order.count = roll_phase(random_state, k_phase_narrow);
        else if (order.count == k_phase_hover)
            order.count = roll_phase(random_state, k_phase_wide);
    }
    const int32_t wide_a = draw(random_state, k_wait_wide);
    const int32_t wide_b = draw(random_state, k_wait_wide);
    const int32_t step_a = draw(random_state, k_step_bound);
    const int32_t step_b = draw(random_state, k_step_bound);
    order.extra = wide_a + wide_b + step_a + step_b + k_wait_add;
    const int32_t half = scale_half(velocity_extent(definition, motion_of(unit, hooks)));
    const int32_t again = velocity_extent(target_def, motion_of(target, hooks));
    if (half > again) {
        const int32_t cut_wide = draw(random_state, k_wait_wide);
        const int32_t cut_step = draw(random_state, k_step_bound);
        order.extra -= cut_wide + cut_step;
    }
    if (order.extra < k_wait_least)
        order.extra = draw(random_state, k_wait_short_bound) + k_wait_bump;
}

[[nodiscard]] uint16_t weapon_range(const KingdomsUnit& unit, const VtolBuildHooks& hooks) {
    const int32_t slot = need(hooks.weapon_slot, "weapon_slot")(hooks.context, unit);
    const KingdomsWeapon* weapon =
        need(hooks.slot_weapon, "slot_weapon")(hooks.context, unit, slot);
    if (weapon == nullptr)
        missing("weapon");
    if (weapon->air_to_air_distance != 0)
        return weapon->air_to_air_distance;
    return definition_of(unit, hooks).air_to_air_distance;
}

[[nodiscard]] bool
order_skips(const KingdomsUnitDef& definition, KingdomsOrder& order, const VtolBuildHooks& hooks) {
    const bool flyer = (definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    const uint8_t primary = named_index(hooks, flyer ? k_vtol_mobile : k_mobile);
    bool matched = order.kind == primary;
    if (!matched) {
        const uint8_t secondary = named_index(hooks, flyer ? k_vtol_help : k_help);
        matched = order.kind == secondary;
    }
    return matched && order.extra >= k_priority_high;
}

void issue_one(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const VtolVec3& position,
    int32_t select_wide,
    int32_t select_bit,
    int32_t argument,
    uint16_t order_def,
    KingdomsGame& game,
    uint8_t& stuck,
    const VtolBuildHooks& hooks
) {
    const bool flyer = (definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    const uint32_t bit = game.command_flags & k_command_high;
    const uint32_t wide = bit != 0 ? 0xffffffffu : 0u;
    const int32_t priority =
        static_cast<int32_t>((wide & static_cast<uint32_t>(k_priority_mask)) + 1u);
    IssueCall call{};
    call.index = named_index(hooks, flyer ? k_vtol_mobile_upper : k_mobile);
    call.select_wide = select_wide;
    call.select_bit = select_bit;
    call.unit = &unit;
    call.zero = 0;
    call.position = &position;
    call.order_def = order_def;
    call.priority = priority;
    call.argument = argument;
    call.one = k_fixed_one;
    if (need(hooks.issue_mobile, "issue_mobile")(hooks.context, call) != 0)
        stuck = static_cast<uint8_t>(k_fixed_one);
}

} // namespace

static_assert(vtol_build_not_implemented.size() == 0);

/// Piece extent of a VTOL. A road motion word scales by the road multiplier, a
/// water word by the water multiplier, and neither word returns the speed limit.
int32_t sim_vtol_piece_extent(
    const KingdomsUnit& unit, const KingdomsUnitDef& definition, uint16_t motion_word
) {
    if ((motion_word & k_motion_road) != 0)
        return multiply_shift(definition.road_multiplier, unit.speed_limit);
    if ((motion_word & k_motion_water) != 0)
        return multiply_shift(definition.water_multiplier, unit.speed_limit);
    return unit.speed_limit;
}

/// Snaps the build footprint to the cursor and stores the rectangle on the match.
uint32_t sim_probe_build_footprint(
    KingdomsGame& game,
    const KingdomsUnitDef* definitions,
    int32_t definition_count,
    const VtolBuildHooks& hooks
) {
    const KingdomsUnitDef& definition = selected_definition(game, definitions, definition_count);
    const int32_t cell_x = snap_cell(game.point_x, definition.footprint_x);
    const int32_t cell_y = snap_cell(game.point_y, definition.footprint_z);
    game.drag_x0 = cell_x << k_cell_store;
    game.drag_y0 = cell_y << k_cell_store;
    game.drag_x1 = game.drag_x0 + (static_cast<int32_t>(definition.footprint_x) << k_cell_store);
    game.drag_y1 = game.drag_y0 + (static_cast<int32_t>(definition.footprint_z) << k_cell_store);
    KingdomsPlayer& seat = local_player(game);
    const uint32_t packed = (static_cast<uint32_t>(static_cast<uint16_t>(cell_y)) << k_shift) |
                            static_cast<uint16_t>(cell_x);
    const uint32_t yard =
        need(hooks.yard_test, "yard_test")(hooks.context, definition, packed, 0, seat, 0);
    game.command_flags =
        (game.command_flags & ~k_command_bit7) | ((yard & k_low_bit) << k_bit7_shift);
    const uint8_t height =
        (game.command_flags & k_command_bit7) != 0
            ? need(hooks.place_byte, "place_byte")(hooks.context)
            : need(hooks.footprint_height, "footprint_height")(hooks.context, definition, packed);
    const int32_t raised = static_cast<int32_t>(height) << k_shift;
    game.drag_z0 = raised;
    game.drag_z1 = raised;
    return (game.command_flags >> k_bit7_shift) & k_low_bit;
}

/// Adjusts a named build count on one unit, and posts add or sub when the seat matches.
void sim_issue_build_by_name(
    const char* name,
    KingdomsUnit& unit,
    int32_t amount,
    const KingdomsGame& game,
    OrderPieceEnv& pieces,
    const VtolBuildHooks& hooks
) {
    if (unit.seat_byte == game.periodic_seat) {
        const char* text = amount > 0 ? k_add_build : k_sub_build;
        need(hooks.play_build_sound, "play_build_sound")(
            hooks.context, text, build_priority, 0, build_volume
        );
    }
    if (find_text(name, k_make_weapon) != nullptr) {
        int32_t slot = -1;
        if (find_text(name, k_make_weapon_1) != nullptr)
            slot = k_slot_first;
        else if (find_text(name, k_make_weapon_2) != nullptr)
            slot = k_slot_second;
        else if (find_text(name, k_make_weapon_3) != nullptr)
            slot = k_slot_third;
        if (slot < 0)
            return;
        const uint8_t index = named_index(hooks, k_build_weapon);
        sim_adjust_piece_count(unit, index, static_cast<uint32_t>(slot), amount, pieces);
        return;
    }
    const uint16_t id = need(hooks.type_id, "type_id")(hooks.context, name);
    if (id == 0)
        return;
    const char* build = k_building;
    if (unit.motion != 0) {
        const bool flyer =
            (definition_of(unit, hooks).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
        build = flyer ? k_vtol_mobile : k_mobile;
    }
    const uint8_t index = named_index(hooks, build);
    sim_adjust_piece_count(unit, index, id, amount, pieces);
}

/// Issues a mobile build to each selected builder of the local seat.
uint8_t sim_issue_mobile_build(
    const MobileBuildSource& source,
    int32_t argument,
    KingdomsGame& game,
    const KingdomsUnitDef* definitions,
    int32_t definition_count,
    OrderQueueEnv& env,
    const VtolBuildHooks& hooks
) {
    int32_t select_wide = (source.select_bits & k_select_pair) != 0 ? k_fixed_one : 0;
    int32_t select_bit = static_cast<int32_t>((source.select_bits >> k_select_shift) & k_low_bit);
    if ((game.command_flags & k_command_high) != 0 && select_bit != 0) {
        select_wide = 0;
        select_bit = 0;
    }
    const KingdomsUnitDef& definition = selected_definition(game, definitions, definition_count);
    const int32_t cell_x = snap_cell(game.point_x, definition.footprint_x);
    const int32_t cell_y = snap_cell(game.point_y, definition.footprint_z);
    const VtolVec3 position{
        (static_cast<int32_t>(definition.footprint_x) + cell_x * k_cell_pair) << k_cell_shift,
        game.drag_z0,
        (static_cast<int32_t>(definition.footprint_z) + cell_y * k_cell_pair) << k_cell_shift
    };
    KingdomsPlayer& seat = local_player(game);
    const VtolUnitSpan span = need(hooks.seat_units, "seat_units")(hooks.context, seat);
    if (span.begin > span.end)
        return 0;
    if (span.begin == nullptr)
        missing("unit");
    uint8_t stuck = 0;
    for (KingdomsUnit* unit = span.begin; unit <= span.end; ++unit) {
        if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (unit->flags & k_unit_held) != 0 ||
            (unit->flags & k_unit_can_build) == 0)
            continue;
        const KingdomsUnitDef& built = definition_of(*unit, hooks);
        if ((built.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) == 0)
            continue;
        if ((built.capability_flags & OA_KINGDOMS_CAP_BUILDER_LIMITED) != 0 &&
            need(hooks.build_list_has, "build_list_has")(hooks.context, *unit, game.order_def) == 0)
            continue;
        bool skip = false;
        if (select_wide != 0 && select_bit == 0 && unit->node_list != 0) {
            KingdomsOrder* order = order_at(env, unit->node_list);
            if (order == nullptr)
                missing("order");
            while (order != nullptr) {
                if (order_skips(built, *order, hooks)) {
                    skip = true;
                    break;
                }
                if (order->next == 0)
                    break;
                order = order_at(env, order->next);
                if (order == nullptr)
                    missing("order");
            }
        }
        if (!skip)
            issue_one(
                *unit,
                built,
                position,
                select_wide,
                select_bit,
                argument,
                game.order_def,
                game,
                stuck,
                hooks
            );
    }
    return stuck;
}

/// One step of a VTOL reclaim. A live target returns 7. The third word is ignored.
int32_t sim_order_vtol_reclaim(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t order_bits,
    OrderQueueEnv& env,
    std::span<const oa::kingdoms::sim::map::MapPlot> plots,
    const VtolBuildHooks& hooks
) {
    (void)order_bits;
    if (order.target != 0)
        return 7;
    if (order.state == 0) {
        if (unit.motion == 0)
            return 7;
        const KingdomsUnitDef& definition = definition_of(unit, hooks);
        if ((definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
            return 7;
        if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_RECLAIM) == 0)
            return 7;
        if (!corner_present(order.span_a, order.span_c, order.span_b))
            return 7;
        if (!corner_present(order.span_d, order.span_f, order.span_e))
            return 7;
        if (order.span_a > order.span_d || order.span_c > order.span_f)
            return 7;
        need(hooks.begin_flight, "begin_flight")(hooks.context, unit, order, 0, 0);
        return 1;
    }
    if (order.state == 1) {
        const VtolVec3 point{
            clamp_corner(order.span_a, order.span_d, unit.pos_x),
            average_toward_zero(order.span_e, order.span_b),
            clamp_corner(order.span_c, order.span_f, unit.pos_z)
        };
        void* goal = goal_from(order, point, k_goal_bytes, env, hooks);
        attach_limit(order, goal, static_cast<uint16_t>(k_goal_limit_reclaim), hooks);
        order.pieces = k_pieces_move;
        return 1;
    }
    if (order.state != 2)
        return 7;
    VtolVec3 found{};
    const VtolVec3 first = corner0_of(order);
    const VtolVec3 second = corner1_of(order);
    if (need(hooks.search_area, "search_area")(hooks.context, unit, first, second, found) == 0)
        return 5;
    const VtolVec3 current = order_point(order);
    const oa::kingdoms::sim::map::MapPlot* here =
        oa::kingdoms::sim::map::map_plot_cell_at_world(require_game(env), plots, current);
    const oa::kingdoms::sim::map::MapPlot* there =
        oa::kingdoms::sim::map::map_plot_cell_at_world(*env.game, plots, found);
    if (here == there)
        return 8;
    order.pos_x = found.x;
    order.pos_y = found.y;
    order.pos_z = found.z;
    const VtolVec3 updated = order_point(order);
    const uint8_t index = choose_script(env, static_cast<uint32_t>(k_script_code), unit, updated);
    if (index == 0)
        return 8;
    if (!queue_built(unit, index, &updated.x, 0, 0, 0, env))
        return 8;
    return 3;
}

/// One step of a VTOL reclaim over an area.
int32_t sim_order_vtol_reclaim_area(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t order_bits,
    int32_t altitude_stamp,
    KingdomsGame& game,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const VtolBuildHooks& hooks
) {
    if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) == 0)
        return 7;
    if (order.target == 0 || (order_bits & k_order_area_stop) != 0)
        return 5;
    KingdomsUnit& target = target_of(order, hooks);
    if ((target.activity & k_activity_search) != 0 || (target.flags & k_class_mask) == 0 ||
        (target.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (target.flags & k_unit_held) != 0)
        return 5;
    if (altitude_stamp == game.altitude_limit) {
        climb_off_ceiling(unit, order, game, env, hooks);
        return 2;
    }
    if (need(hooks.within_span, "within_span")(hooks.context, unit, k_span_arg, k_span_five) != 0) {
        if ((order.marks & k_mark_far) != 0 && draw(random_state, k_coin) == 0) {
            if (order.next == 0) {
                need(hooks.release_follow, "release_follow")(hooks.context, unit);
            } else {
                KingdomsOrder* next = order_at(env, order.next);
                if (next == nullptr)
                    missing("order");
                if ((next->marks & k_mark_keep) == 0 || (next->marks & k_mark_drop) != 0)
                    need(hooks.release_follow, "release_follow")(hooks.context, unit);
            }
            return 8;
        }
        order.marks |= k_mark_far;
        int32_t tag = 0;
        if (order.extra >= k_wait_formation) {
            const uint32_t borrowed = order.limit != 0 ? 0xffffffffu : 0u;
            tag = static_cast<int32_t>((borrowed & static_cast<uint32_t>(k_extra_and)) - 1u);
        }
        const uint8_t index = named_index(hooks, k_formation);
        if (!queue_built(unit, index, nullptr, 0, tag, k_fill_tail, env))
            return 7;
        return 0;
    }
    if ((order.marks & k_mark_far) != 0 && draw(random_state, k_mark_roll) == 0)
        order.marks &= k_mark_clear;
    if (order.state == 0) {
        if (unit.motion == 0)
            return 7;
        if ((definition_of(unit, hooks).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
            return 7;
        choose_phase(unit, order, target, random_state, hooks);
        return 1;
    }
    if (order.state != 1)
        return 7;
    const int32_t length =
        planar_length(difference(unit.pos_x, target.pos_x), difference(unit.pos_z, target.pos_z));
    const int32_t bound = static_cast<int16_t>(static_cast<uint32_t>(length) >> k_shift);
    const uint16_t range = weapon_range(unit, hooks);
    const int32_t first = draw(random_state, bound);
    const int32_t second = draw(random_state, bound);
    const int32_t third = draw(random_state, bound);
    if (first + second + third > static_cast<int32_t>(range) * k_range_scale)
        return 5;
    if (order.extra <= 0) {
        const int32_t roll = draw(random_state, k_roll_bound);
        uint32_t bits = roll != 0 ? 0xffffffffu : 0u;
        bits = (bits & ~0xffu) | ((bits & 0xffu) & static_cast<uint32_t>(k_roll_and));
        return static_cast<int32_t>(bits + static_cast<uint32_t>(k_roll_add));
    }
    if (order.count < k_phase_hover) {
        const int32_t sample = hover_sample(order, random_state);
        VtolVec3 point{};
        const int32_t scale = hover_scale(order.extra);
        if (order.count == 1) {
            const int32_t extent =
                sim_vtol_piece_extent(unit, definition_of(unit, hooks), motion_of(unit, hooks));
            offset_by_heading(
                unit, heading_wide(unit, random_state), multiply_shift(extent, scale), point
            );
        } else if (order.count == 2) {
            offset_by_heading(
                unit,
                heading_back(unit, random_state),
                multiply_shift(scaled_speed(unit, hooks), scale),
                point
            );
        } else {
            offset_by_heading(
                unit,
                heading_forward(unit, random_state),
                multiply_shift(scaled_speed(unit, hooks), scale),
                point
            );
        }
        void* goal = goal_from(order, point, k_goal_bytes, env, hooks);
        need(hooks.set_goal_limit, "set_goal_limit")(
            hooks.context, goal, static_cast<uint16_t>(k_goal_limit_hover)
        );
        finish_hover(order, goal, sample, game, hooks);
        return 2;
    }
    const int32_t sample = far_sample(order, random_state);
    uint32_t heading = 0;
    if (order.count == k_phase_hover)
        heading = heading_wide(unit, random_state);
    else if (order.count == k_phase_back)
        heading = heading_back(unit, random_state);
    else
        heading = heading_forward(unit, random_state);
    void* storage = take_goal_bytes(env, k_area_goal_bytes);
    VtolVec3 point{};
    offset_by_heading(unit, unit.heading, k_scatter_radius, point);
    const VtolVec3 zero{};
    void* goal =
        need(hooks.bind_area_goal, "bind_area_goal")(hooks.context, storage, order, point, zero);
    need(hooks.aim_goal, "aim_goal")(hooks.context, goal, static_cast<uint16_t>(heading));
    finish_hover(order, goal, sample, game, hooks);
    return 2;
}

/// One step of a VTOL mobile build.
int32_t sim_order_vtol_mobile_build(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t order_bits,
    int32_t altitude_stamp,
    KingdomsGame& game,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const VtolBuildHooks& hooks
) {
    if ((order_bits & k_order_cancel) != 0) {
        send_activity(unit, 0, env);
        return 5;
    }
    const bool missing_target = order.target == 0 || (order_bits & k_order_target_lost) != 0;
    KingdomsUnit* aimed = nullptr;
    if (!missing_target) {
        aimed = &target_of(order, hooks);
        const bool feature =
            (definition_of(*aimed, hooks).trait_flags & OA_KINGDOMS_TRAIT_FEATURE) != 0;
        if (!feature &&
            ((aimed->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (aimed->flags & k_unit_held) != 0)) {
            if (order.extra >= k_priority_high) {
                reissue_mobile(order, game, env, hooks);
                return 0;
            }
            need(hooks.chatter, "chatter")(hooks.context, unit, k_terminated);
            send_activity(unit, 0, env);
            return 8;
        }
    }
    if (missing_target) {
        if (order.extra >= k_priority_high) {
            reissue_mobile(order, game, env, hooks);
            return 0;
        }
        need(hooks.chatter, "chatter")(hooks.context, unit, k_terminated);
        send_activity(unit, 0, env);
        return 8;
    }
    KingdomsUnit& target = *aimed;
    if (altitude_stamp == game.altitude_limit) {
        climb_off_ceiling(unit, order, game, env, hooks);
        return 0;
    }
    if (unit.stage >= k_stage_step_out) {
        const int32_t rolled = draw(random_state, k_step_bound);
        const int32_t scaled = (rolled + static_cast<int32_t>(unit.footprint_x))
                               << k_distance_shift;
        const uint8_t index = named_index(hooks, k_step_out);
        if (!queue_built(unit, index, nullptr, scaled, 0, 0, env))
            return 8;
        sleep_order(order, k_sleep_delay, game);
        send_activity(unit, 0, env);
        return 0;
    }
    if (order.state > 5)
        return 7;
    if (order.state == 0) {
        if (unit.motion == 0)
            return 7;
        if ((definition_of(unit, hooks).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
            return 7;
        if (need(hooks.begin_query, "begin_query")(hooks.context, unit, target) == 0) {
            if (order.extra < k_priority_high)
                return 8;
            reissue_mobile(order, game, env, hooks);
            return 0;
        }
        need(hooks.run_script, "run_script")(hooks.context, unit, k_maybe, 0, k_script_arg);
        need(hooks.begin_flight, "begin_flight")(hooks.context, unit, order, 0, 0);
        return 1;
    }
    if (order.state == 1) {
        order.limit = 0;
        const VtolVec3 point = unit_point(target);
        void* goal = goal_from(order, point, k_goal_bytes, env, hooks);
        const auto limit = static_cast<uint16_t>(
            static_cast<uint32_t>(definition_of(unit, hooks).build_distance) << k_build_shift
        );
        attach_limit(order, goal, limit, hooks);
        order.pieces = k_pieces_move;
        return 1;
    }
    if (order.state == 2) {
        if ((order_bits & k_order_bit_remove) != 0)
            return 8;
        if (zero_or_unordered(target.build_remaining))
            return 5;
        need(hooks.notify_unit, "notify_unit")(hooks.context, unit, k_notify_code);
        const uint32_t full = need(hooks.heading_between, "heading_between")(
            hooks.context, unit_point(unit), unit_point(target)
        );
        const uint32_t delta = (full & ~0xffffu) | ((full - unit.heading) & 0xffffu);
        need(hooks.turn_toward, "turn_toward")(hooks.context, unit, order, delta);
        send_activity(unit, k_activity_on, env);
        return 1;
    }
    if (order.state == 3) {
        uint32_t heading = need(hooks.heading_between, "heading_between")(
            hooks.context, unit_point(unit), unit_point(target)
        );
        heading = static_cast<uint32_t>(
            static_cast<int32_t>(heading) - draw(random_state, k_heading_jitter)
        );
        heading = static_cast<uint32_t>(
            static_cast<int32_t>(heading) + draw(random_state, k_heading_jitter)
        );
        const uint32_t spread_a = static_cast<uint32_t>(draw(random_state, k_spread_bound));
        uint32_t magnitude = (spread_a << k_shift) - spread_a;
        const uint32_t spread_b = static_cast<uint32_t>(draw(random_state, k_spread_bound));
        magnitude += spread_b;
        magnitude += definition_of(unit, hooks).build_distance;
        magnitude <<= k_shift;
        const auto word = static_cast<uint16_t>(heading);
        const int32_t sine =
            -oa::base::game_math::sine_scaled(word, static_cast<int32_t>(magnitude));
        const int32_t cosine =
            -oa::base::game_math::cosine_scaled(word, static_cast<int32_t>(magnitude));
        const VtolVec3 point{
            difference(target.pos_x, sine), target.pos_y, difference(target.pos_z, cosine)
        };
        void* goal = goal_from(order, point, k_goal_bytes, env, hooks);
        need(hooks.set_goal_heading, "set_goal_heading")(hooks.context, goal, word);
        need(hooks.attach_goal, "attach_goal")(hooks.context, order, goal);
        order.state = 5;
        return 4;
    }
    if (order.state == 4) {
        if ((unit.flags & k_unit_stay_bits) != 0 && draw(random_state, k_stay_bound) != 0)
            return 1;
        order.state = 3;
        return 4;
    }
    const float step = static_cast<float>(
        static_cast<double>(definition_of(unit, hooks).worker_time) *
        std::bit_cast<double>(k_worker_scale_bits)
    );
    if (need(hooks.advance_build, "advance_build")(hooks.context, unit, target, step) != 0) {
        need(hooks.step_script, "step_script")(hooks.context, unit, 0, 0);
        need(hooks.step_script, "step_script")(hooks.context, target, k_script_arg, 0);
    }
    if (!zero_or_unordered(target.build_remaining)) {
        sleep_order(order, k_sleep_delay, game);
        order.pieces |= k_pieces_low;
        order.state = 4;
        return 4;
    }
    send_activity(unit, 0, env);
    if (order.extra < k_priority_high)
        return 5;
    const int32_t park_a = draw(random_state, k_park_bound);
    const int32_t park_b = draw(random_state, k_park_bound);
    const int32_t park_c = draw(random_state, k_park_bound);
    const int32_t summed = park_a + park_b + park_c;
    const uint32_t trait = definition_of(unit, hooks).trait_flags;
    const int32_t kind =
        static_cast<int32_t>((((trait >> k_trait_shift) & 1u) << k_kind_shift) | 1u);
    ParkCall park{};
    park.index = named_index(hooks, k_park);
    park.one = k_fixed_one;
    park.target = &target;
    park.distance = (summed + kind) << k_distance_shift;
    need(hooks.queue_park, "queue_park")(hooks.context, park);
    reissue_mobile(order, game, env, hooks);
    return 0;
}

} // namespace oa::kingdoms::sim::orders
