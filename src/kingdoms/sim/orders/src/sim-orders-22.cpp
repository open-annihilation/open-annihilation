// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Activity bits, the drag rectangle, and the build or move issued from it.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/sim/selection_shared.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::orders {
namespace {

constexpr uint8_t k_notice_kind = 0x11;
constexpr uint8_t k_activity_on = 0x01;
constexpr uint8_t k_activity_mark = 0x04;
constexpr uint8_t k_activity_building = 0x08;
constexpr int32_t k_callback_code = 0x20;
constexpr uint8_t k_status_one = 1;
constexpr uint8_t k_status_two = 2;
constexpr uint32_t k_reclaim_resurrect_animate =
    OA_KINGDOMS_CAP_CAN_RECLAIM | OA_KINGDOMS_CAP_CAN_RESURRECT | OA_KINGDOMS_CAP_CAN_ANIMATE;
constexpr int32_t k_plot_limit = 4;
constexpr int32_t k_plot_best = 0x1869f;
constexpr int32_t k_hot_best = 0x7fff0000;
constexpr int64_t k_score_scale = 0x8000;
constexpr int32_t k_score_shift = 16;
constexpr int32_t k_square_shift = 32;
constexpr uint32_t k_crt_multiplier = 214013u;
constexpr uint32_t k_crt_increment = 2531011u;
constexpr int32_t k_crt_shift = 16;
constexpr uint32_t k_crt_mask = 0x7fffu;
constexpr int32_t k_word_shift = 16;
constexpr uint32_t k_low_mask = 0xffffff00u;
constexpr uint32_t k_slot_mask = 0xffffu;
constexpr uint32_t k_low_bit = 1u;
constexpr int32_t k_param_closed = -1;
constexpr double k_center_scale = 65536.0;
constexpr uint32_t k_distance_unit = 3000u;
constexpr int32_t k_rand_span = 0x8000;
constexpr int32_t k_node_limit = 10000000;
constexpr int32_t k_countdown_reset = 0x7fffffff;
constexpr uint32_t k_group_mask = 0xcu;
constexpr int32_t k_shift_index = 3;
constexpr int32_t k_mark_bit = 9;
constexpr uint32_t k_close_bit = 2u;
constexpr uint32_t k_queue_move = 0x400u;
constexpr uint8_t k_mode_move = 2;
constexpr uint8_t k_mode_place = 0x0e;
constexpr uint8_t k_mode_command = 1;
constexpr uint32_t k_flag_armed = 2u;
constexpr uint32_t k_flag_drag = 4u;
constexpr uint32_t k_show_default = 0x13u;
constexpr uint32_t k_command_area = 0x0cu;
constexpr uint32_t k_command_carry = 6u;
constexpr uint32_t k_command_one = 1u;
constexpr uint32_t k_command_target = 3u;
constexpr uint32_t k_mark_all = 0x3fu;
/// Bit 5 of an order mark mask selects the reclaim marks.
constexpr uint32_t k_mark_reclaim_bit = 0x20u;
constexpr int32_t k_target_passes = 3;
constexpr int32_t k_issue_zero = 0;
constexpr int32_t k_issue_one = 1;
constexpr uint32_t k_unit_stride = 0x138u;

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

[[nodiscard]] int32_t high_word(int32_t packed) noexcept {
    return static_cast<int32_t>(
        static_cast<int16_t>(static_cast<uint32_t>(packed) >> k_word_shift)
    );
}

[[nodiscard]] int32_t wrap_sub(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t wrap_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t high_square(int32_t value) noexcept {
    const auto product = static_cast<int64_t>(value) * static_cast<int64_t>(value);
    return static_cast<int32_t>(static_cast<uint64_t>(product) >> k_square_shift);
}

[[nodiscard]] int32_t wrap_square(int32_t value) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(value) * static_cast<uint32_t>(value));
}

[[nodiscard]] uint8_t low_of(uint32_t value) noexcept {
    return static_cast<uint8_t>(value);
}

void set_low(uint32_t& slot, uint8_t value) noexcept {
    slot = (slot & k_low_mask) | value;
}

[[nodiscard]] bool live_free(uint32_t flags) noexcept {
    return (flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (flags & k_order_held) == 0;
}

[[nodiscard]] bool live_selected(uint32_t flags) noexcept {
    return live_free(flags) && (flags & k_order_selected) != 0;
}

struct Window {
    uint32_t begin{};
    uint32_t end{};
    bool empty{true};
};

[[nodiscard]] Window local_window(const KingdomsGame& game) noexcept {
    const KingdomsPlayer& player = game.players[game.local_seat];
    Window window;
    window.begin = player.units_begin;
    window.end = player.units_end;
    window.empty = window.begin > window.end;
    return window;
}

[[nodiscard]] KingdomsUnit*
unit_by_slot(const KingdomsGame& game, const IssueTables& tables, uint32_t slot) {
    const uint32_t begin = game.unit_array_begin;
    const uint32_t end = game.unit_array_end;
    const uint32_t address = begin + slot * k_unit_stride;
    if (address == 0 || address < begin || address > end)
        return nullptr;
    if (tables.units == nullptr || slot >= tables.unit_count)
        not_implemented("unit pool");
    return &tables.units[slot];
}

[[nodiscard]] KingdomsUnit&
unit_at(const KingdomsGame& game, const IssueTables& tables, uint32_t address) {
    const uint32_t begin = game.unit_array_begin;
    const uint32_t end = game.unit_array_end;
    if (address == 0 || address < begin || address > end || tables.units == nullptr)
        not_implemented("unit pool");
    const uint32_t delta = address - begin;
    if (delta % k_unit_stride != 0)
        not_implemented("unit pool");
    const uint32_t slot = delta / k_unit_stride;
    if (slot >= tables.unit_count)
        not_implemented("unit pool");
    return tables.units[slot];
}

[[nodiscard]] KingdomsUnit*
unit_by_address(const KingdomsGame& game, const IssueTables& tables, uint32_t address) {
    const uint32_t begin = game.unit_array_begin;
    const uint32_t end = game.unit_array_end;
    if (address == 0 || address < begin || address > end)
        return nullptr;
    if (tables.units == nullptr)
        not_implemented("unit pool");
    const uint32_t delta = address - begin;
    if (delta % k_unit_stride != 0)
        not_implemented("unit pool");
    const uint32_t slot = delta / k_unit_stride;
    if (slot >= tables.unit_count)
        not_implemented("unit pool");
    return &tables.units[slot];
}

[[nodiscard]] const KingdomsUnitDef&
definition_of(const KingdomsUnit& unit, const IssueTables& tables) {
    if (tables.definitions == nullptr || unit.def >= tables.definition_count)
        not_implemented("unit definition");
    return tables.definitions[unit.def];
}

[[nodiscard]] KingdomsOrder& node_at(const IssueTables& tables, oa_ref32 ref) {
    if (tables.nodes == nullptr || ref >= tables.node_count)
        not_implemented("order nodes");
    return tables.nodes[ref];
}

[[nodiscard]] ScriptMachineMarks& machine_of(const KingdomsUnit& unit, const IssueTables& tables) {
    if (tables.machines == nullptr || unit.script_machine >= tables.machine_count)
        not_implemented("script machine");
    return tables.machines[unit.script_machine];
}

[[nodiscard]] KingdomsPlayer& player_of(const KingdomsUnit& unit, const IssueOrderHooks& hooks) {
    KingdomsPlayer* player =
        need(hooks.player_from_ref, "player_from_ref")(hooks.context, unit.seat);
    if (player == nullptr)
        not_implemented("unit seat");
    return *player;
}

/// A unit's whole map numbers, for the shared screen-box test.
struct UnitMapAccess {
    [[nodiscard]] static int32_t map_x(const KingdomsUnit& unit) noexcept {
        return high_word(unit.pos_x);
    }

    [[nodiscard]] static int32_t map_y(const KingdomsUnit& unit) noexcept {
        return high_word(unit.pos_y);
    }

    [[nodiscard]] static int32_t map_z(const KingdomsUnit& unit) noexcept {
        return high_word(unit.pos_z);
    }
};

[[nodiscard]] bool unit_in_drag_box(
    const KingdomsGame& game,
    const KingdomsUnit& unit,
    int32_t left,
    int32_t right,
    int32_t top,
    int32_t bottom
) noexcept {
    const oa::sim::selection_shared::ScreenBox box{left, right, top, bottom};
    return oa::sim::selection_shared::unit_in_screen_box<KingdomsUnit, UnitMapAccess>(
        unit, box, game.view_x, game.view_y, 0, 0
    );
}

[[nodiscard]] bool in_command_rect(const CommandRect& rect, int32_t x, int32_t y) noexcept {
    return x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom;
}

[[nodiscard]] const CursorObject& cursor_of(const IssueOrderHooks& hooks) {
    const CursorObject* object = need(hooks.cursor_object, "cursor_object")(hooks.context);
    if (object == nullptr)
        not_implemented("cursor_object");
    return *object;
}

void push_unit(UnitList& list, KingdomsUnit* unit, const char* name) {
    if (list.units == nullptr || list.count < 0 || list.capacity < 0 || list.count >= list.capacity)
        list_full(name);
    list.units[list.count] = unit;
    ++list.count;
}

void clear_list(UnitList& list) noexcept {
    list.count = 0;
}

/// The local seat's inclusive window as a run of units. False when the window is empty.
[[nodiscard]] bool seat_run(
    const KingdomsGame& game, const IssueTables& tables, const KingdomsUnit*& first, uint32_t& count
) {
    const Window window = local_window(game);
    if (window.empty)
        return false;
    const KingdomsUnit& begin = unit_at(game, tables, window.begin);
    const KingdomsUnit& end = unit_at(game, tables, window.end);
    first = &begin;
    count = static_cast<uint32_t>(&end - &begin) + 1u;
    return true;
}

[[nodiscard]] int32_t selected_count(const KingdomsGame& game, const IssueTables& tables) {
    const KingdomsUnit* first = nullptr;
    uint32_t count{};
    if (!seat_run(game, tables, first, count))
        return 0;
    return oa::sim::selection_shared::count_where(first, count, [](const KingdomsUnit& unit) {
        return live_selected(unit.flags);
    });
}

[[nodiscard]] uint8_t lookup_script(const IssueOrderHooks& hooks, const char* name) {
    uint8_t id = 0;
    need(hooks.script_id, "script_id")(hooks.context, &id, name);
    return id;
}

[[nodiscard]] const ScriptKind& script_of(const IssueTables& tables, uint32_t script_id) {
    const uint8_t id = low_of(script_id);
    if (id >= tables.scripts.size())
        not_implemented("script table");
    return tables.scripts[id];
}

[[nodiscard]] const oa::kingdoms::sim::map::CellPoint* as_point(const int32_t* point) noexcept {
    return reinterpret_cast<const oa::kingdoms::sim::map::CellPoint*>(point);
}

[[nodiscard]] int32_t
command_allowed(const IssueOrderHooks& hooks, const KingdomsGame& game, uint32_t command) {
    const IssueRoutineEnvs& envs = hooks.envs;
    if (envs.command_world == nullptr)
        not_implemented("command_world");
    if (envs.command_hooks == nullptr)
        not_implemented("command_hooks");
    return order_command_allowed_without_target(
        command, game, *envs.command_world, *envs.command_hooks
    );
}

[[nodiscard]] uint8_t choose_id(
    const IssueOrderHooks& hooks,
    const KingdomsGame& game,
    uint32_t command,
    KingdomsUnit& selected,
    KingdomsUnit* target,
    const int32_t* point
) {
    const IssueRoutineEnvs& envs = hooks.envs;
    if (envs.choice_hooks == nullptr)
        not_implemented("choice_hooks");
    if (envs.choice_view == nullptr)
        not_implemented("choice_view");
    return sim_choose_order_script(
        *envs.choice_hooks,
        game,
        *envs.choice_view,
        envs.choice_assist,
        command,
        selected,
        target,
        as_point(point),
        0
    );
}

void issue_one(
    const IssueOrderHooks& hooks,
    uint32_t script_id,
    int32_t group_bits,
    int32_t shift_bit,
    KingdomsUnit& selected,
    KingdomsUnit* target,
    const int32_t* point,
    int32_t param_5,
    int32_t param_6,
    int32_t tail_a,
    int32_t tail_b
) {
    if (hooks.envs.queue == nullptr)
        not_implemented("order queue");
    (void)sim_issue_pickup(
        low_of(script_id),
        group_bits,
        shift_bit,
        selected,
        target,
        point,
        param_5,
        param_6,
        tail_a,
        tail_b,
        *hooks.envs.queue
    );
}

[[nodiscard]] int32_t crt_draw(uint32_t& seed) noexcept {
    seed = seed * k_crt_multiplier + k_crt_increment;
    return static_cast<int32_t>((seed >> k_crt_shift) & k_crt_mask);
}

[[nodiscard]] int32_t group_bits_of(uint32_t flags) noexcept {
    return (flags & k_group_mask) != 0 ? k_issue_one : k_issue_zero;
}

[[nodiscard]] int32_t shift_bit_of(uint32_t flags) noexcept {
    return static_cast<int32_t>((flags >> k_shift_index) & k_low_bit);
}

[[nodiscard]] int32_t scale_center(int32_t quot) noexcept {
    return static_cast<int32_t>(static_cast<double>(quot) * k_center_scale);
}

[[nodiscard]] int32_t cursor_score(const KingdomsUnitDef& definition) noexcept {
    const int64_t scaled =
        (static_cast<int64_t>(definition.extent_width_y) * k_score_scale) >> k_score_shift;
    const int32_t mixed = static_cast<int32_t>(
        static_cast<uint32_t>(static_cast<int32_t>(scaled)) +
        static_cast<uint32_t>(definition.extent_width_z)
    );
    const int64_t product =
        static_cast<int64_t>(definition.extent_width_x) * static_cast<int64_t>(mixed);
    return static_cast<int32_t>(product >> k_score_shift);
}

[[nodiscard]] bool node_skips(
    const KingdomsUnit& unit,
    const IssueTables& tables,
    const IssueOrderHooks& hooks,
    int32_t group_bits,
    int32_t shift_bit
) {
    if (group_bits == 0 || shift_bit != 0)
        return false;
    if ((definition_of(unit, tables).trait_flags & OA_KINGDOMS_TRAIT_BUILDER) == 0)
        return false;
    if ((unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0)
        return false;
    oa_ref32 ref = unit.node_list;
    if (ref == 0)
        return false;
    while (ref != 0) {
        KingdomsOrder& node = node_at(tables, ref);
        const bool fly = (definition_of(unit, tables).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
        const uint8_t mobile = lookup_script(hooks, fly ? "VTOL_MobileBuild" : "MOBILEBUILD");
        bool matched = node.kind == mobile;
        if (!matched) {
            const uint8_t help = lookup_script(hooks, fly ? "VTOL_HelpBuild" : "HelpBuild");
            matched = node.kind == help;
        }
        if (matched && node.extra >= k_node_limit)
            return true;
        ref = node.next;
    }
    return false;
}

struct IssueWork {
    KingdomsGame& game;
    const IssueTables& tables;
    const IssueOrderHooks& hooks;
    uint32_t command{};
    uint32_t script_id{};
    int32_t* point{};
    int32_t param_5{};
    int32_t param_6{};
    UnitList& collected;
    UnitList& local_units;
    uint32_t& random_state;
    int32_t group_bits{};
    int32_t shift_bit{};
    KingdomsUnit* excluded{};
    int32_t center_x{};
    int32_t center_z{};
    int32_t limit{};
    int32_t countdown{};
};

void queue_close_move(IssueWork& work) {
    if ((work.game.command_flags & k_queue_move) == 0 || work.game.order_mode != k_mode_move)
        return;
    const uint8_t vtol = lookup_script(work.hooks, "VTOL_Move");
    if (low_of(work.script_id) == vtol)
        work.param_6 = k_param_closed;
}

void queue_far_move(IssueWork& work) {
    if ((work.game.command_flags & k_queue_move) == 0 || work.game.order_mode != k_mode_move)
        return;
    const int32_t forced = k_param_closed;
    const uint8_t ground = lookup_script(work.hooks, "Move_Ground");
    if (low_of(work.script_id) == ground)
        work.param_6 = forced;
    const uint8_t vtol = lookup_script(work.hooks, "VTOL_Move");
    if (low_of(work.script_id) == vtol)
        work.param_6 = forced;
    const uint8_t quick = lookup_script(work.hooks, "QMove");
    if (low_of(work.script_id) == quick)
        work.param_6 = forced;
}

void issue_toward_point(IssueWork& work, KingdomsUnit& unit) {
    if (work.point != nullptr) {
        const ScriptKind& record = script_of(work.tables, work.script_id);
        if ((record.marks & k_close_bit) != 0) {
            const int32_t dx = wrap_sub(unit.pos_x, work.center_x);
            const int32_t dz = wrap_sub(unit.pos_z, work.center_z);
            const int32_t high = wrap_add(high_square(dx), high_square(dz));
            if (high <= work.limit) {
                if (low_of(work.script_id) == 0)
                    return;
                queue_close_move(work);
                int32_t adjusted[3] = {
                    wrap_sub(wrap_add(unit.pos_x, work.point[0]), work.center_x),
                    work.point[1],
                    wrap_sub(wrap_add(unit.pos_z, work.point[2]), work.center_z),
                };
                issue_one(
                    work.hooks,
                    work.script_id,
                    work.group_bits,
                    work.shift_bit,
                    unit,
                    work.excluded,
                    adjusted,
                    work.param_5,
                    work.param_6,
                    k_issue_zero,
                    k_issue_zero
                );
                return;
            }
        }
    }
    if (low_of(work.script_id) == 0)
        return;
    queue_far_move(work);
    issue_one(
        work.hooks,
        work.script_id,
        work.group_bits,
        work.shift_bit,
        unit,
        work.excluded,
        work.point,
        work.param_5,
        work.param_6,
        k_issue_zero,
        k_issue_zero
    );
}

bool standing_accepts(IssueWork& work, KingdomsUnit& unit) {
    const uint8_t id =
        choose_id(work.hooks, work.game, work.command, unit, work.excluded, &work.game.point_x);
    set_low(work.script_id, id);
    if (id == 0)
        return false;
    const KingdomsUnitDef& definition = definition_of(unit, work.tables);
    const uint8_t fire = lookup_script(work.hooks, "Standing_FireOrder");
    if (id == fire && (definition.capability_flags & OA_KINGDOMS_CAP_FIRE_STAND) == 0)
        return false;
    const uint8_t move = lookup_script(work.hooks, "Standing_MoveOrder");
    if (id == move && (definition.capability_flags & OA_KINGDOMS_CAP_MOBILE_STAND) == 0)
        return false;
    const uint8_t order = lookup_script(work.hooks, "Standing_UnitOrder");
    if (id == order && (definition.capability_flags & OA_KINGDOMS_CAP_UNIT_STAND) == 0)
        return false;
    if (work.countdown <= 0) {
        const ScriptKind& record = script_of(work.tables, work.script_id);
        const IssueRoutineEnvs& envs = work.hooks.envs;
        if (envs.sound_hooks == nullptr)
            not_implemented("sound_hooks");
        sim_play_order_sound(
            unit,
            record.code,
            envs.sound_override,
            envs.sound_voice,
            std::span<const KingdomsUnitDef>(work.tables.definitions, work.tables.definition_count),
            *envs.sound_hooks
        );
        work.countdown = k_countdown_reset;
    }
    return true;
}

void issue_area(IssueWork& work, KingdomsUnit& unit, int32_t flag) {
    const uint8_t id = choose_id(work.hooks, work.game, k_command_area, unit, nullptr, nullptr);
    set_low(work.script_id, id);
    if (id == 0)
        return;
    const int32_t group = flag == 0 ? k_issue_one : work.group_bits;
    if (work.hooks.envs.queue == nullptr)
        not_implemented("order queue");
    order_issue_built(
        low_of(work.script_id),
        group,
        unit,
        nullptr,
        nullptr,
        k_issue_zero,
        k_issue_zero,
        work.shift_bit,
        k_issue_one,
        &work.game.drag_x0,
        &work.game.drag_x1,
        *work.hooks.envs.queue
    );
}

void issue_targets(IssueWork& work, KingdomsUnit& unit) {
    int32_t left = 0;
    int32_t right = 0;
    int32_t top = 0;
    int32_t bottom = 0;
    order_drag_rectangle(work.game, left, right, top, bottom);
    append_units_in_drag(work.game, work.tables, work.local_units, left, right, top, bottom);
    int32_t first = k_issue_one;
    int32_t index = 0;
    while (work.local_units.units != nullptr && index < work.local_units.count) {
        KingdomsUnit* target = work.local_units.units[index];
        work.excluded = target;
        const uint8_t id =
            choose_id(work.hooks, work.game, k_command_carry, unit, target, &target->pos_x);
        set_low(work.script_id, id);
        if (id != 0) {
            const int32_t group = first != 0 ? work.group_bits : k_issue_one;
            issue_one(
                work.hooks,
                work.script_id,
                group,
                work.shift_bit,
                unit,
                target,
                &target->pos_x,
                work.param_5,
                work.param_6,
                k_issue_one,
                k_issue_zero
            );
            first = 0;
        }
        ++index;
    }
}

/// Returns true when the whole issue stops.
[[nodiscard]] bool drag_for_unit(IssueWork& work, KingdomsUnit& unit) {
    int32_t left = 0;
    int32_t right = 0;
    int32_t top = 0;
    int32_t bottom = 0;
    order_drag_rectangle(work.game, left, right, top, bottom);
    sim_collect_units(work.game, work.tables, work.hooks, work.collected, left, right, top, bottom);
    if (command_allowed(work.hooks, work.game, work.command) == 0)
        return true;
    const uint8_t command = low_of(work.command);
    if (command == k_command_carry) {
        if (selection_is_single_transport(work.game, work.tables, k_issue_zero) != 0)
            issue_targets(work, unit);
        return false;
    }
    if (command == k_command_one &&
        selection_is_single_transport(work.game, work.tables, k_issue_one) != 0 &&
        selection_has_weapon(work.game, work.tables) == 0 &&
        selection_has_reclaim_or_animate(work.game, work.tables) == 0) {
        issue_targets(work, unit);
        return false;
    }
    if (command == k_command_area) {
        issue_area(work, unit, k_issue_one);
        return false;
    }
    int32_t flag = k_issue_one;
    const int32_t count = work.collected.units == nullptr ? 0 : work.collected.count;
    if (count == 1) {
        KingdomsUnit* target = work.collected.units[0];
        work.excluded = target;
        const uint8_t id =
            choose_id(work.hooks, work.game, k_command_target, unit, target, &target->pos_x);
        set_low(work.script_id, id);
        if (id == 0)
            return false;
        issue_one(
            work.hooks,
            work.script_id,
            work.group_bits,
            work.shift_bit,
            unit,
            target,
            &target->pos_x,
            work.param_5,
            k_issue_zero,
            k_issue_one,
            k_issue_zero
        );
        flag = 0;
    } else {
        for (int32_t step = 0; step < count * k_target_passes; ++step) {
            const int32_t live = work.collected.units == nullptr ? 0 : work.collected.count;
            const uint32_t pick =
                oa::base::game_math::random_bounded(work.random_state, static_cast<uint32_t>(live));
            KingdomsUnit* target = work.collected.units[pick];
            work.excluded = target;
            const uint8_t id =
                choose_id(work.hooks, work.game, k_command_target, unit, target, &target->pos_x);
            set_low(work.script_id, id);
            if (id == 0)
                continue;
            const int32_t group = flag != 0 ? work.group_bits : k_issue_one;
            issue_one(
                work.hooks,
                work.script_id,
                group,
                work.shift_bit,
                unit,
                target,
                &target->pos_x,
                work.param_5,
                work.param_6,
                k_issue_one,
                k_issue_zero
            );
            flag = 0;
        }
    }
    if (command == k_command_one && flag != 0)
        issue_area(work, unit, flag);
    return false;
}

void show_default(const IssueOrderHooks& hooks) {
    need(hooks.show_command, "show_command")(hooks.context, static_cast<int32_t>(k_show_default));
}

void show_result(const IssueOrderHooks& hooks, uint32_t command, int32_t flag) {
    const int32_t value =
        need(hooks.command_result, "command_result")(hooks.context, command, flag);
    need(hooks.show_command, "show_command")(hooks.context, value);
}

} // namespace

void net_send_unit_activity(
    KingdomsUnit& unit, uint32_t mask, uint32_t value, const IssueOrderHooks& hooks
) {
    const uint8_t old = unit.activity;
    const uint8_t next = value != 0 ? static_cast<uint8_t>(old | low_of(mask))
                                    : static_cast<uint8_t>(static_cast<uint8_t>(~mask) & old);
    unit.activity = next;
    if (next == old)
        return;
    const uint8_t turned_on = static_cast<uint8_t>(static_cast<uint8_t>(~old) & next);
    const uint8_t turned_off = static_cast<uint8_t>(static_cast<uint8_t>(~next) & old);
    if ((turned_on & k_activity_on) != 0) {
        need(hooks.start_script, "start_script")(
            hooks.context, unit.script, "Activate", k_issue_zero, k_issue_one
        );
    }
    if ((turned_off & k_activity_on) != 0) {
        need(hooks.start_script, "start_script")(
            hooks.context, unit.script, "Deactivate", k_issue_zero, k_issue_one
        );
    }
    if ((turned_off & k_activity_building) != 0) {
        need(hooks.start_script, "start_script")(
            hooks.context, unit.script, "StopBuilding", k_issue_zero, k_issue_one
        );
    }
    if ((turned_on & k_activity_mark) != 0) {
        need(hooks.walk_callbacks, "walk_callbacks")(hooks.context, unit, k_callback_code);
    }
    KingdomsPlayer& seat = player_of(unit, hooks);
    if (seat.occupied == 0 || (seat.status != k_status_one && seat.status != k_status_two))
        return;
    ActivityNotice notice{};
    notice.kind = k_notice_kind;
    notice.slot = unit.slot_index;
    notice.activity = unit.activity;
    need(hooks.send_notice, "send_notice")(hooks.context, seat.directplay_id, notice);
}

void order_drag_rectangle(
    const KingdomsGame& game, int32_t& left, int32_t& right, int32_t& top, int32_t& bottom
) {
    const oa::sim::selection_shared::ScreenBox box = oa::sim::selection_shared::screen_box(
        high_word(game.drag_x0),
        high_word(game.drag_z0),
        high_word(game.drag_y0),
        high_word(game.drag_x1),
        high_word(game.drag_z1),
        high_word(game.drag_y1),
        game.view_x,
        game.view_y,
        0,
        0
    );
    left = box.min_x;
    right = box.max_x;
    top = box.min_y;
    bottom = box.max_y;
}

int32_t selection_has_weapon(const KingdomsGame& game, const IssueTables& tables) {
    const KingdomsUnit* first = nullptr;
    uint32_t count{};
    if (!seat_run(game, tables, first, count))
        return 0;
    const bool found =
        oa::sim::selection_shared::any_where(first, count, [&](const KingdomsUnit& unit) {
            return live_selected(unit.flags) &&
                   (definition_of(unit, tables).capability_flags & OA_KINGDOMS_CAP_WEAPON1) != 0;
        });
    return found ? 1 : 0;
}

int32_t selection_has_reclaim_or_animate(const KingdomsGame& game, const IssueTables& tables) {
    const KingdomsUnit* first = nullptr;
    uint32_t count{};
    if (!seat_run(game, tables, first, count))
        return 0;
    const bool found =
        oa::sim::selection_shared::any_where(first, count, [&](const KingdomsUnit& unit) {
            return live_selected(unit.flags) && (definition_of(unit, tables).capability_flags &
                                                 k_reclaim_resurrect_animate) != 0;
        });
    return found ? 1 : 0;
}

int32_t selection_is_single_transport(
    const KingdomsGame& game, const IssueTables& tables, int32_t skip_weapon
) {
    const KingdomsUnit* first = nullptr;
    uint32_t count{};
    if (!seat_run(game, tables, first, count))
        return 0;
    const int32_t carriers =
        oa::sim::selection_shared::count_where(first, count, [&](const KingdomsUnit& unit) {
            if (!live_selected(unit.flags))
                return false;
            const KingdomsUnitDef& definition = definition_of(unit, tables);
            if (skip_weapon != 0 && (definition.capability_flags & OA_KINGDOMS_CAP_WEAPON1) != 0)
                return false;
            return (definition.capability_flags & OA_KINGDOMS_CAP_CAN_TRANSPORT) != 0;
        });
    return carriers == k_issue_one ? k_issue_one : k_issue_zero;
}

void append_units_in_drag(
    const KingdomsGame& game,
    const IssueTables& tables,
    UnitList& out,
    int32_t left,
    int32_t right,
    int32_t top,
    int32_t bottom
) {
    clear_list(out);
    const Window window = local_window(game);
    if (window.empty)
        return;
    for (uint32_t address = window.begin; address <= window.end; address += k_unit_stride) {
        KingdomsUnit& unit = unit_at(game, tables, address);
        if (!live_free(unit.flags))
            continue;
        if (!unit_in_drag_box(game, unit, left, right, top, bottom))
            continue;
        push_unit(out, &unit, "local_units");
    }
}

void sim_collect_units(
    const KingdomsGame& game,
    const IssueTables& tables,
    const IssueOrderHooks& hooks,
    UnitList& out,
    int32_t left,
    int32_t right,
    int32_t top,
    int32_t bottom
) {
    clear_list(out);
    const uint32_t end = game.unit_array_end;
    const uint32_t first = game.unit_array_begin + k_unit_stride;
    if (first > end)
        return;
    const KingdomsPlayer& local = game.players[game.local_seat];
    for (uint32_t address = first; address <= end; address += k_unit_stride) {
        KingdomsUnit& unit = unit_at(game, tables, address);
        if (!live_free(unit.flags))
            continue;
        KingdomsPlayer& owner = player_of(unit, hooks);
        if (owner.index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
            not_implemented("seat alliance");
        if (local.allied[owner.index] != 0)
            continue;
        if (need(hooks.unit_in_sight, "unit_in_sight")(hooks.context, &local, &unit) == 0)
            continue;
        if (!unit_in_drag_box(game, unit, left, right, top, bottom))
            continue;
        push_unit(out, &unit, "drag_units");
    }
}

void refresh_selected_order_marks(
    KingdomsGame& game,
    const IssueTables& tables,
    KingdomsUnit** cursor,
    const IssueOrderHooks& hooks
) {
    if (cursor == nullptr)
        not_implemented("order cursor");
    KingdomsUnit* battle = nullptr;
    const uint32_t slot = need(hooks.battle_slot, "battle_slot")(hooks.context);
    if ((slot & k_slot_mask) != 0) {
        KingdomsUnit* unit = unit_by_slot(game, tables, slot & k_slot_mask);
        if (unit != nullptr && (unit->flags & OA_KINGDOMS_UNIT_ALIVE) != 0)
            battle = unit;
    }
    KingdomsUnit* hover = need(hooks.hover_unit, "hover_unit")(hooks.context, game);
    KingdomsUnit* pointed = *cursor;
    auto builds = [&](KingdomsUnit* unit) {
        return unit != nullptr && definition_of(*unit, tables).build_list_b != 0;
    };
    auto reclaims = [&](KingdomsUnit* unit) {
        return unit != nullptr &&
               (definition_of(*unit, tables).capability_flags & OA_KINGDOMS_CAP_CAN_RECLAIM) != 0;
    };
    const bool build = builds(pointed) || builds(battle) || builds(hover);
    const bool reclaim = reclaims(pointed) || reclaims(battle) || reclaims(hover);
    const Window window = local_window(game);
    if (window.empty)
        return;
    for (uint32_t address = window.begin; address <= window.end; address += k_unit_stride) {
        KingdomsUnit& unit = unit_at(game, tables, address);
        if (!live_free(unit.flags))
            continue;
        if (&unit == *cursor || &unit == battle || &unit == hover) {
            need(hooks.mark_order, "mark_order")(
                hooks.context, &unit, k_mark_all, cursor, k_issue_one, k_issue_one
            );
            continue;
        }
        if ((unit.flags & k_order_selected) != 0) {
            need(hooks.mark_order, "mark_order")(
                hooks.context, &unit, k_mark_all, cursor, k_issue_zero, k_issue_one
            );
            continue;
        }
        if (!build && !reclaim) {
            ScriptMachineMarks& machine = machine_of(unit, tables);
            machine.first = 0;
            machine.second = 0;
            continue;
        }
        uint32_t mask{};
        if (reclaim)
            mask |= k_mark_reclaim_bit;
        if (build)
            mask |= 1u;
        need(hooks.mark_order, "mark_order")(
            hooks.context, &unit, mask, cursor, k_issue_one, k_issue_zero
        );
    }
}

uint16_t
unit_under_cursor(KingdomsGame& game, const IssueTables& tables, const IssueOrderHooks& hooks) {
    uint16_t chosen = 0;
    if (tables.command_rect == nullptr)
        not_implemented("command rectangle");
    const bool hit = in_command_rect(*tables.command_rect, game.mouse_x, game.mouse_y);
    // The cursor object is asked for its mode only after a hit.
    bool hot_walk = false;
    if (hit)
        hot_walk = cursor_of(hooks).mode == 0;
    if (hot_walk) {
        if (game.hot_ids == 0)
            return 0;
        int32_t best = k_hot_best;
        if (game.hot_index > 0) {
            if (tables.hot_ids == nullptr ||
                static_cast<uint32_t>(game.hot_index) > tables.hot_capacity) {
                not_implemented("hot ids");
            }
            for (int32_t index = 0; index < game.hot_index; ++index) {
                const uint16_t id = tables.hot_ids[index];
                if (id == 0)
                    continue;
                KingdomsUnit* unit = unit_by_slot(game, tables, id);
                if (unit == nullptr || !live_free(unit->flags))
                    continue;
                if (need(hooks.cursor_hits_unit, "cursor_hits_unit")(
                        hooks.context, unit, &game.mouse_x
                    ) == 0) {
                    continue;
                }
                const int32_t score = cursor_score(definition_of(*unit, tables));
                if (score < best) {
                    chosen = unit->slot_index;
                    best = score;
                }
            }
        }
    } else {
        const int32_t inside = need(hooks.inside_command_rect, "inside_command_rect")(
            hooks.context, cursor_of(hooks), game.mouse_x, game.mouse_y
        );
        if (low_of(static_cast<uint32_t>(inside)) == 0)
            return 0;
        if (game.plot_count > 0) {
            if (tables.plots == nullptr ||
                static_cast<uint32_t>(game.plot_count) > tables.plot_capacity) {
                not_implemented("plot marks");
            }
            int32_t best = k_plot_best;
            for (int32_t index = 0; index < game.plot_count; ++index) {
                const PlotMark& mark = tables.plots[index];
                const int32_t distance = wrap_add(
                    wrap_square(wrap_sub(mark.x, game.mouse_x)),
                    wrap_square(wrap_sub(mark.z, game.mouse_y))
                );
                if (distance >= k_plot_limit || distance >= best)
                    continue;
                best = distance;
                chosen = mark.id;
            }
        }
    }
    if (chosen == 0)
        return 0;
    KingdomsUnit* unit = unit_by_slot(game, tables, chosen);
    if (unit == nullptr || (unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 ||
        (unit->flags & k_order_occupancy) != 0) {
        return chosen;
    }
    if (unit->carrier == 0)
        return 0;
    KingdomsUnit* carrier = unit_by_address(game, tables, unit->carrier);
    if (carrier == nullptr)
        not_implemented("unit pool");
    if ((carrier->flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (carrier->flags & k_order_held) == 0)
        return carrier->slot_index;
    return 0;
}

void issue_command_at_point(
    KingdomsGame& game,
    const IssueTables& tables,
    int32_t* point,
    UnitList& collected,
    const IssueOrderHooks& hooks
) {
    bool place = (game.command_flags & k_flag_armed) != 0;
    if (!place && cursor_of(hooks).mode != 0) {
        const int32_t inside = need(hooks.inside_command_rect, "inside_command_rect")(
            hooks.context, cursor_of(hooks), point[0], point[1]
        );
        place = low_of(static_cast<uint32_t>(inside)) != 0;
    }
    if (place && game.order_mode == k_mode_place) {
        if (hooks.envs.footprint_hooks == nullptr)
            not_implemented("footprint_hooks");
        (void)sim_probe_build_footprint(
            game,
            tables.definitions,
            static_cast<int32_t>(tables.definition_count),
            *hooks.envs.footprint_hooks
        );
        show_default(hooks);
        return;
    }
    if ((game.command_flags & k_flag_drag) == 0) {
        show_default(hooks);
        return;
    }
    game.hover_unit = unit_under_cursor(game, tables, hooks);
    if (need(hooks.drag_held, "drag_held")(hooks.context, game) == 0) {
        show_result(hooks, game.order_mode, k_issue_zero);
        return;
    }
    if (selected_count(game, tables) <= 0) {
        show_default(hooks);
        return;
    }
    if (command_allowed(hooks, game, game.order_mode) == 0) {
        show_default(hooks);
        return;
    }
    if (game.order_mode != k_mode_command) {
        show_result(hooks, game.order_mode, k_issue_one);
        return;
    }
    if (selection_has_weapon(game, tables) != 0) {
        if (selection_has_reclaim_or_animate(game, tables) == 0) {
            show_result(hooks, k_command_target, k_issue_one);
            return;
        }
        int32_t left = 0;
        int32_t right = 0;
        int32_t top = 0;
        int32_t bottom = 0;
        order_drag_rectangle(game, left, right, top, bottom);
        sim_collect_units(game, tables, hooks, collected, left, right, top, bottom);
        const uint32_t code =
            collected.units != nullptr && collected.count != 0 ? k_command_target : k_command_area;
        show_result(hooks, code, k_issue_one);
        return;
    }
    if (selection_has_reclaim_or_animate(game, tables) != 0) {
        show_result(hooks, k_command_area, k_issue_one);
        return;
    }
    if (selection_is_single_transport(game, tables, k_issue_one) == 0) {
        show_default(hooks);
        return;
    }
    show_result(hooks, k_command_carry, k_issue_one);
}

void sim_issue_build_or_move(
    KingdomsGame& game,
    const IssueTables& tables,
    const OrderGesture& gesture,
    uint32_t command,
    uint32_t script_id,
    int32_t* point,
    int32_t param_5,
    int32_t param_6,
    int32_t param_7,
    UnitList& collected,
    UnitList& local_units,
    uint32_t& random_state,
    uint32_t& crt_seed,
    const IssueOrderHooks& hooks
) {
    IssueWork work{
        game,
        tables,
        hooks,
        command,
        script_id,
        point,
        param_5,
        param_6,
        collected,
        local_units,
        random_state,
        group_bits_of(gesture.flags),
        shift_bit_of(gesture.flags),
    };
    int32_t gate = 0;
    if (low_of(command) == 0) {
        const ScriptKind& record = script_of(tables, script_id);
        gate = static_cast<int32_t>((record.marks >> k_mark_bit) & 1u);
    } else {
        gate = static_cast<int32_t>(sim_order_code_passes(command));
    }
    if (gate != 0 && param_7 == 0)
        work.excluded = need(hooks.hover_unit, "hover_unit")(hooks.context, game);
    const Window window = local_window(game);
    if (window.empty)
        return;
    int32_t count = 0;
    int32_t sum_x = 0;
    int32_t sum_z = 0;
    for (uint32_t address = window.begin; address <= window.end; address += k_unit_stride) {
        KingdomsUnit& unit = unit_at(game, tables, address);
        if (!live_selected(unit.flags) || &unit == work.excluded)
            continue;
        ++count;
        sum_x += high_word(unit.pos_x);
        sum_z += high_word(unit.pos_z);
    }
    if (count == 0)
        return;
    work.center_x = scale_center(sum_x / count);
    work.center_z = scale_center(sum_z / count);
    work.limit = static_cast<int32_t>(static_cast<uint32_t>(count) * k_distance_unit);
    const int32_t draw = crt_draw(crt_seed);
    const auto product = static_cast<int64_t>(draw) * static_cast<int64_t>(count);
    work.countdown = static_cast<int32_t>(product / k_rand_span);
    for (uint32_t address = window.begin; address <= window.end; address += k_unit_stride) {
        KingdomsUnit& unit = unit_at(game, tables, address);
        const bool kept = live_selected(unit.flags) && &unit != work.excluded;
        if (kept && !node_skips(unit, tables, hooks, work.group_bits, work.shift_bit)) {
            const bool command_set = low_of(command) != 0;
            if (!command_set && param_7 == 0) {
                issue_toward_point(work, unit);
            } else if (!command_set || param_7 != 0) {
                if (drag_for_unit(work, unit))
                    return;
            } else if (standing_accepts(work, unit)) {
                issue_toward_point(work, unit);
            }
        }
        --work.countdown;
    }
}

void issue_move_when_command_armed(
    KingdomsGame& game,
    const IssueTables& tables,
    const OrderGesture& gesture,
    UnitList& collected,
    UnitList& local_units,
    uint32_t& random_state,
    uint32_t& crt_seed,
    const IssueOrderHooks& hooks
) {
    if (selected_count(game, tables) <= 0)
        return;
    if (game.order_mode != k_mode_command)
        return;
    if (command_allowed(hooks, game, k_command_one) == 0)
        return;
    sim_issue_build_or_move(
        game,
        tables,
        gesture,
        k_command_one,
        0,
        nullptr,
        k_issue_zero,
        k_issue_one,
        k_issue_one,
        collected,
        local_units,
        random_state,
        crt_seed,
        hooks
    );
}

} // namespace oa::kingdoms::sim::orders
