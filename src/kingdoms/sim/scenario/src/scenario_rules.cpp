// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rules of a map's scenario: conditions, actions and the pass each second.

#include "oa/kingdoms/sim/scenario/scenario_rules.hpp"

#include "scattered_point.hpp"
#include "oa/base/rand15.hpp"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/kingdoms/sim/scenario.hpp"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string_view>

namespace oa::kingdoms::sim::scenario {
namespace {

constexpr uint32_t ticks_per_second = 30;
constexpr int32_t every_player = -1;
constexpr int32_t no_area = -1;
constexpr uint16_t any_type = 0;
constexpr uint8_t local_status = 1, reserve_status = 2, remote_status = 3;

enum class Action : int32_t {
    count_down = 0,
    count_up = 1,
    set_variable = 2,
    add_variable = 3,
    subtract_variable = 4,
    win = 5,
    lose = 6,
    place_unit = 7,
    destroy_units = 8,
    take_units = 9,
    first_hit = 10,
    second_hit = 11,
    show_clock = 12,
    message = 13,
    rest_rule = 14,
    move_units = 15,
    stop_mana = 16,
    set_mana = 17,
    add_mana = 18,
    subtract_mana = 19,
    let_mana_flow = 20,
    allies_win = 21,
    allies_lose = 22,
    enemies_win = 23,
    enemies_lose = 24,
    message_with_variable = 25,
    place_monarch = 26
};

/// Stops when the match did not bind a service a rule uses.
template <class T>
T required(T service, const char* name) {
    if (!service)
        not_implemented(name);
    return service;
}

/// Ends a match whose rules need more room than the seat's list has.
[[noreturn]] void list_full(const char* list) {
    std::fprintf(stderr, "scenario %s list full\n", list);
    std::abort();
}

core::units::UnitEnv& environment(const ScenarioRuleHooks& hooks) {
    const auto& script = *required(hooks.script, "scenario services");
    return *required(script.units, "scenario unit environment");
}

KingdomsGame& game_of(const ScenarioRuleHooks& hooks) {
    return *required(environment(hooks).game, "scenario game");
}

/// The seat a record's rules belong to.
KingdomsPlayer& rule_player(const map::AreaLoadRecord& seat, const ScenarioRuleHooks& hooks) {
    if (seat.head.seat < 0 || seat.head.seat >= OA_KINGDOMS_PLAYER_COUNT)
        not_implemented("scenario rule seat");
    return game_of(hooks).players[seat.head.seat];
}

const KingdomsPlayerInfo& info_of(const KingdomsPlayer& player, const ScenarioRuleHooks& hooks) {
    const auto& script = *hooks.script;
    return *required(
        required(script.player_info, "scenario player info")(script.context, player),
        "scenario player info"
    );
}

/// A seat in play: it has an owner, and room for units or no unit built yet.
bool in_play(const KingdomsPlayer& player) {
    return player.occupied != 0 && player.status >= local_status &&
           player.status <= remote_status && player.index != OA_KINGDOMS_PLAYER_COUNT &&
           (player.unit_limit != 0 || player.units_built == 0);
}

/// A seat in play whose player does not only watch.
bool competes(const KingdomsPlayer& player, const ScenarioRuleHooks& hooks) {
    return in_play(player) && !(info_of(player, hooks).flags_hi & OA_KINGDOMS_INFO_HI_OPEN);
}

template <class Seat>
auto* find_counter(Seat& seat, int32_t number) {
    auto* const end = seat.counters + seat.counter_count;
    auto* const found = std::find_if(seat.counters, end, [number](const map::SeatCounter& item) {
        return item.number == number;
    });
    return found == end ? nullptr : found;
}

template <class Seat>
auto* find_variable(Seat& seat, uint8_t code) {
    auto* const end = seat.notes + seat.note_count;
    auto* const found = std::find_if(seat.notes, end, [code](const map::SeatNote& item) {
        return item.code == code;
    });
    return found == end ? nullptr : found;
}

/// The first total of a type in one list; any type takes the list's first.
int32_t total_of(const ScenarioScript& cart, const map::ListWords& list, uint16_t type) {
    constexpr int32_t stride = sizeof(ScenarioCount);
    for (int32_t at = list.begin; at != list.end; at += stride) {
        const ScenarioCount item = cart.counts[static_cast<size_t>(at / stride)];
        if (item.type_index == type || type == any_type)
            return static_cast<int32_t>(item.count);
    }
    return 0;
}

const map::AreaRecord& area_at(const map::AreaLoadRecord& seat, int32_t index) {
    if (index < 0 || index >= seat.area_count)
        not_implemented("scenario area");
    return seat.areas[index];
}

bool inside(const map::AreaRecord& area, const KingdomsUnit& unit) {
    const int32_t x = unit.cell[0];
    const int32_t z = unit.cell[1];
    return area.x0 <= x && x <= area.x1 && area.z0 <= z && z <= area.z1;
}

bool of_type(const KingdomsUnit& unit, uint16_t type) {
    return unit.type_index == type || type == any_type;
}

/// A finished unit that no mission holds back.
bool stands_ready(const KingdomsUnit& unit) {
    const float left = unit.build_remaining;
    const bool built = !(left < 0.0F) && !(left > 0.0F);
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
           (unit.flags & map_script::mission_skip) == 0 && built;
}

/// Calls `visit` with every unit slot of a seat, empty ones too.
template <class Visit>
void each_slot(const KingdomsPlayer& player, const ScenarioRuleHooks& hooks, Visit visit) {
    auto& env = environment(hooks);
    if (player.units_begin == 0)
        return;
    for (uint32_t slot = player.units_begin; slot <= player.units_end; ++slot) {
        if (slot >= static_cast<uint32_t>(env.unit_count))
            not_implemented("scenario unit window");
        visit(env.units[slot]);
    }
}

/// Calls `visit` with a seat's units of the action's type inside its first area.
template <class Visit>
void each_in_area(
    const map::AreaLoadRecord& seat,
    const map::TypedField& action,
    const KingdomsPlayer& player,
    const ScenarioRuleHooks& hooks,
    Visit visit
) {
    if (action.name_index == no_area)
        return;
    const auto& area = area_at(seat, action.name_index);
    const uint16_t type = action.type_word;
    each_slot(player, hooks, [&](KingdomsUnit& unit) {
        if (of_type(unit, type) && inside(area, unit))
            visit(unit);
    });
}

int32_t units_in_area(
    const map::AreaLoadRecord& seat,
    const KingdomsPlayer& player,
    uint16_t type,
    int32_t index,
    const ScenarioRuleHooks& hooks
) {
    if (index == no_area)
        return 0;
    const auto& area = area_at(seat, index);
    int32_t found = 0;
    each_slot(player, hooks, [&](const KingdomsUnit& unit) {
        if (of_type(unit, type) && stands_ready(unit) && inside(area, unit))
            ++found;
    });
    return found;
}

/// Tests one seat's total against that of every other competing seat.
///
/// @param most true when the seat needs more than each of them, false for fewer
template <class Total>
bool leads(
    const map::AreaLoadRecord& seat, const ScenarioRuleHooks& hooks, bool most, Total total
) {
    const auto& game = game_of(hooks);
    const int32_t own = total(rule_player(seat, hooks), seat.head.seat);
    for (int32_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        if (i == seat.head.seat || !competes(game.players[i], hooks))
            continue;
        const int32_t other = total(game.players[i], i);
        if (most ? own <= other : other <= own)
            return false;
    }
    return true;
}

/// Counts the competing seats the rule's own seat is not allied with.
int32_t enemies(const map::AreaLoadRecord& seat, const ScenarioRuleHooks& hooks) {
    const auto& own = rule_player(seat, hooks);
    const auto& players = game_of(hooks).players;
    return static_cast<int32_t>(
        std::count_if(players, players + OA_KINGDOMS_PLAYER_COUNT, [&](const auto& player) {
            return competes(player, hooks) && own.allied[player.index] == 0;
        })
    );
}

/// The resource pool of the rule's seat, or null when it has none.
KingdomsPlayerPool* pool_of(const map::AreaLoadRecord& seat, const ScenarioRuleHooks& hooks) {
    const auto& env = environment(hooks);
    const oa_ref32 reference = rule_player(seat, hooks).float_object;
    if (!reference)
        return nullptr;
    if (!env.pools || reference > static_cast<uint32_t>(env.pool_count))
        not_implemented("scenario resource pool");
    return env.pools + (reference - 1);
}

void set_counter(map::AreaLoadRecord& seat, const map::TypedField& action, uint8_t counts_up) {
    const int32_t number = action.first;
    if (auto* counter = find_counter(seat, number)) {
        counter->counts_up = counts_up;
        counter->value = action.second;
        return;
    }
    if (seat.counter_count >= map::seat_counter_limit)
        list_full("counter");
    seat.counters[seat.counter_count++] = {number, counts_up, action.second};
}

void set_variable(map::AreaLoadRecord& seat, const map::TypedField& action) {
    if (auto* variable = find_variable(seat, action.mark)) {
        variable->value = action.first;
        return;
    }
    if (seat.note_count >= map::seat_note_limit)
        list_full("variable");
    seat.notes[seat.note_count++] = {action.mark, action.first};
}

/// Adds to a variable that exists, wrapping at 32 bits.
void change_variable(map::AreaLoadRecord& seat, uint8_t code, uint32_t amount) {
    if (auto* variable = find_variable(seat, code))
        variable->value = static_cast<int32_t>(static_cast<uint32_t>(variable->value) + amount);
}

void place(
    const KingdomsPlayer& player,
    uint32_t type,
    const map::CellPoint& point,
    const ScenarioRuleHooks& hooks
) {
    static_cast<void>(core::units::sim_place_unit(
        environment(hooks), player.index, type, point.x, point.y, point.z, 1, 1, 0, 0, 1
    ));
}

/// Places one unit on the first free cell of the action's area.
void place_in_area(
    const map::AreaLoadRecord& seat, const map::TypedField& action, const ScenarioRuleHooks& hooks
) {
    if (action.name_index == no_area)
        return;
    const auto& env = environment(hooks);
    const uint16_t type = action.type_word;
    if (type >= env.def_count)
        not_implemented("scenario unit definition");
    const auto& def = required(env.defs, "scenario unit definitions")[type];
    const auto& heights = *required(hooks.script->heights, "scenario footprint heights");
    map::CellPoint point{};
    map::find_free_cell(
        point.x,
        point.y,
        point.z,
        &area_at(seat, action.name_index),
        &def,
        game_of(hooks),
        env.plots.data(),
        env.units,
        env.unit_count,
        heights
    );
    map::map_snap_immobile_to_cell(def, point.x, point.y, point.z, heights);
    place(rule_player(seat, hooks), type, point, hooks);
}

/// Places the monarch of the seat's side at the seat's start.
void place_monarch(const map::AreaLoadRecord& seat, const ScenarioRuleHooks& hooks) {
    const auto& script = *hooks.script;
    auto& game = game_of(hooks);
    const auto& player = rule_player(seat, hooks);
    const uint8_t side = info_of(player, hooks).side;
    if (side >= std::size(game.sides))
        not_implemented("scenario side");
    map::CellPoint point{};
    if (required(script.marker_point, "scenario start marker")(
            script.context, game, point, player.roster_flag
        ) == 0)
        point = scattered_point(game, *required(hooks.minstd_state, "scenario start generator"));
    const uint32_t type =
        required(script.type_id, "scenario unit type")(script.context, game.sides[side].commander);
    place(player, static_cast<uint16_t>(type), point, hooks);
}

/// Sends the seat's ready units in the first area to the middle of the second.
void move_units(
    const map::AreaLoadRecord& seat, const map::TypedField& action, const ScenarioRuleHooks& hooks
) {
    constexpr uint32_t move_command = 2;
    constexpr int32_t cell_bits = 20;
    if (action.name_index_b == no_area)
        return;
    const auto& target = area_at(seat, action.name_index_b);
    const auto middle = [](int32_t from, int32_t to) {
        const auto across =
            static_cast<int32_t>(static_cast<uint32_t>(to) - static_cast<uint32_t>(from));
        const auto cell =
            static_cast<int16_t>(static_cast<int16_t>(across / 2) + static_cast<int16_t>(from));
        return static_cast<int32_t>(static_cast<uint32_t>(int32_t{cell}) << cell_bits);
    };
    const orders::OrderPoint point{middle(target.x0, target.x1), 0, middle(target.z0, target.z1)};
    const int32_t position[]{point.x, point.y, point.z};
    auto& queue = *required(hooks.queue, "scenario order queue");
    each_in_area(seat, action, rule_player(seat, hooks), hooks, [&](KingdomsUnit& unit) {
        if (!stands_ready(unit))
            return;
        const uint8_t kind = orders::sim_choose_order_script(
            *required(queue.choice_hooks, "scenario order choice"),
            game_of(hooks),
            *required(queue.choice_view, "scenario order view"),
            queue.assist_mode,
            move_command,
            unit,
            nullptr,
            &point,
            0
        );
        if (kind == 0 || (queue.orders && !orders::order_store_has_room(*queue.orders)))
            return;
        auto& order = orders::order_store_take(queue);
        orders::order_construct(order, kind, nullptr, position, 0, 0, 0, 0, 0, 0, 0, 0, 0, queue);
        orders::order_queue_at_head(unit, &order, queue);
    });
}

/// Strikes the seat's units of a type in an area with a blow nobody is credited with.
void hit_units(
    const map::AreaLoadRecord& seat,
    const map::TypedField& action,
    uint32_t kind,
    const ScenarioRuleHooks& hooks
) {
    auto& announcements = *required(hooks.announcements, "scenario announcements");
    const int32_t amount = action.first;
    each_in_area(seat, action, rule_player(seat, hooks), hooks, [&](KingdomsUnit& unit) {
        combat::net_send_weapon_hit(announcements, nullptr, unit, amount, kind, 0);
    });
}

/// Gives the seat every other competing seat's units of a type in an area.
void take_units(
    const map::AreaLoadRecord& seat, const map::TypedField& action, const ScenarioRuleHooks& hooks
) {
    const auto& script = *hooks.script;
    auto& game = game_of(hooks);
    auto& own = rule_player(seat, hooks);
    for (int32_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        if (i == seat.head.seat || !competes(game.players[i], hooks))
            continue;
        each_in_area(seat, action, game.players[i], hooks, [&](KingdomsUnit& unit) {
            static_cast<void>(required(script.convert_unit, "scenario change of owner")(
                script.context, unit, own, 0
            ));
        });
    }
}

/// Decides the match for the seats on one side of the rule's own.
///
/// @param allies true for the seats both alliance rows mark, false for those
///        the second row does not
void finish_others(
    const map::AreaLoadRecord& seat, bool allies, bool won, const ScenarioRuleHooks& hooks
) {
    auto& game = game_of(hooks);
    for (int32_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        const auto& player = game.players[i];
        if (i == seat.head.seat || !in_play(player))
            continue;
        auto& own = rule_player(seat, hooks);
        const bool second = core::phases::second_alliance_row(own).allied[i] != 0;
        if (allies ? !second || own.allied[i] == 0 : second)
            continue;
        if (player.status == remote_status)
            required(hooks.send_finish, "scenario result record")(hooks.context, player, won);
        else
            required(hooks.finish, "scenario result")(hooks.context, static_cast<uint8_t>(i), won);
    }
}

void finish_own(const map::AreaLoadRecord& seat, bool won, const ScenarioRuleHooks& hooks) {
    required(hooks.finish, "scenario result")(
        hooks.context, static_cast<uint8_t>(seat.head.seat), won
    );
}

/// A line of talk as long as a message can carry. What does not fit is cut off.
struct Line {
    char text[OA_KINGDOMS_MESSAGE_TEXT_BYTES]{};
    std::size_t length{};

    void add(std::string_view more) {
        const auto taken = std::min(more.size(), std::size(text) - 1 - length);
        std::ranges::copy(more.substr(0, taken), text + length);
        length += taken;
    }

    [[nodiscard]] std::string_view view() const { return {text, length}; }
};

/// Shows a line in the seat's name to one player, or to all of them.
void say(
    const map::AreaLoadRecord& seat,
    int32_t recipient,
    std::string_view text,
    const ScenarioRuleHooks& hooks
) {
    const auto& own = rule_player(seat, hooks);
    Line line;
    line.add({own.name, strnlen(own.name, sizeof own.name)});
    line.add("> ");
    line.add(text);
    const auto& game = game_of(hooks);
    for (const auto& player : std::span(game.players).first(OA_KINGDOMS_PLAYER_COUNT)) {
        if (in_play(player) && (recipient == every_player || player.roster_flag == recipient))
            required(hooks.say, "scenario message")(hooks.context, player, line.text);
    }
}

/// An action's text up to its terminator. A long text runs on into the words after it.
std::string_view text_of(const map::TypedField& action) {
    const auto* bytes = reinterpret_cast<const char*>(&action);
    constexpr std::size_t at = offsetof(map::TypedField, text);
    return {bytes + at, strnlen(bytes + at, sizeof action - at)};
}

/// Puts a number where the text's first whole-number mark stands.
///
/// The text comes from the map file, so no other mark in it is followed.
Line with_number(std::string_view text, int32_t value) {
    Line out;
    bool placed = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char next = i + 1 < text.size() ? text[i + 1] : '\0';
        if (text[i] == '%' && next == '%') {
            out.add("%");
            ++i;
        } else if (text[i] == '%' && (next == 'd' || next == 'i') && !placed) {
            char digits[12]{};
            const auto end = std::to_chars(std::begin(digits), std::end(digits), value).ptr;
            out.add({digits, static_cast<std::size_t>(end - digits)});
            placed = true;
            ++i;
        } else {
            out.add(text.substr(i, 1));
        }
    }
    return out;
}

} // namespace

bool sim_test_scenario_condition(
    const ScenarioScript& cart,
    const map::AreaLoadRecord& seat,
    const PackedCondition& condition,
    const ScenarioRuleHooks& hooks
) {
    const int32_t first = condition.first;
    const int32_t second = condition.second;
    const uint16_t type = condition.unit_type;
    const int32_t region = condition.region;
    const auto seconds = [&] { return game_of(hooks).sim_tick / ticks_per_second; };
    const auto kills = [&](const KingdomsPlayer&, int32_t of) {
        return total_of(cart, seat.head.slots[of].first, type);
    };
    const auto losses = [&](const KingdomsPlayer&, int32_t of) {
        return total_of(cart, seat.head.slots[of].second, type);
    };
    const auto present = [&](const KingdomsPlayer& player, int32_t) {
        return units_in_area(seat, player, type, region, hooks);
    };
    const auto own = [&](const auto& total) {
        return total(rule_player(seat, hooks), seat.head.seat);
    };
    switch (static_cast<ConditionCode>(condition.opcode)) {
    case ConditionCode::starting:
        return seat.head.starting != 0;
    case ConditionCode::after_time:
        return static_cast<uint32_t>(first) < seconds();
    case ConditionCode::before_time:
        return seconds() < static_cast<uint32_t>(first);
    case ConditionCode::counter_above: {
        const auto* counter = find_counter(seat, first);
        return counter && second < counter->value;
    }
    case ConditionCode::counter_below: {
        const auto* counter = find_counter(seat, first);
        return counter && counter->value < second;
    }
    case ConditionCode::kills_above:
        return first < own(kills);
    case ConditionCode::kills_below:
        return own(kills) < first;
    case ConditionCode::most_kills:
        return leads(seat, hooks, true, kills);
    case ConditionCode::fewest_kills:
        return leads(seat, hooks, false, kills);
    case ConditionCode::losses_above:
        return first < own(losses);
    case ConditionCode::losses_below:
        return own(losses) < first;
    case ConditionCode::most_losses:
        return leads(seat, hooks, true, losses);
    case ConditionCode::fewest_losses:
        return leads(seat, hooks, false, losses);
    case ConditionCode::most_in_area:
        return leads(seat, hooks, true, present);
    case ConditionCode::fewest_in_area:
        return leads(seat, hooks, false, present);
    case ConditionCode::area_above:
        return first < own(present);
    case ConditionCode::area_below:
        return own(present) < first;
    case ConditionCode::variable_above: {
        const auto* variable = find_variable(seat, condition.mark);
        return variable && first < variable->value;
    }
    case ConditionCode::variable_below: {
        const auto* variable = find_variable(seat, condition.mark);
        return variable && variable->value < first;
    }
    case ConditionCode::always:
        return true;
    case ConditionCode::enemies_below:
        return enemies(seat, hooks) < first;
    case ConditionCode::enemies_above:
        return first < enemies(seat, hooks);
    case ConditionCode::chance: {
        constexpr double percent = 100.0 / 32768.0;
        const int32_t draw =
            oa::base::rand15::draw15(*required(hooks.chance_state, "scenario chance"));
        return draw * percent < first;
    }
    case ConditionCode::mana_below: {
        const auto* pool = pool_of(seat, hooks);
        return pool && static_cast<double>(pool->level) < first;
    }
    case ConditionCode::mana_above: {
        const auto* pool = pool_of(seat, hooks);
        return pool && first < static_cast<double>(pool->level);
    }
    case ConditionCode::side:
        return info_of(rule_player(seat, hooks), hooks).side == static_cast<uint32_t>(first);
    }
    return false;
}

void sim_run_scenario_action(
    map::AreaLoadRecord& seat,
    map::PackedPair& rule,
    const map::TypedField& action,
    const ScenarioRuleHooks& hooks
) {
    constexpr uint32_t first_hit_kind = 0xc, second_hit_kind = 0xd;
    const int32_t first = action.first;
    switch (static_cast<Action>(action.type)) {
    case Action::count_down:
        set_counter(seat, action, 0);
        break;
    case Action::count_up:
        set_counter(seat, action, 1);
        break;
    case Action::set_variable:
        set_variable(seat, action);
        break;
    case Action::add_variable:
        change_variable(seat, action.mark, static_cast<uint32_t>(first));
        break;
    case Action::subtract_variable:
        change_variable(seat, action.mark, 0U - static_cast<uint32_t>(first));
        break;
    case Action::win:
        finish_own(seat, true, hooks);
        break;
    case Action::allies_lose:
        finish_others(seat, true, false, hooks);
        [[fallthrough]];
    case Action::lose:
        finish_own(seat, false, hooks);
        break;
    case Action::place_unit:
        place_in_area(seat, action, hooks);
        break;
    case Action::destroy_units: {
        auto& announcements = *required(hooks.announcements, "scenario announcements");
        each_in_area(seat, action, rule_player(seat, hooks), hooks, [&](KingdomsUnit& unit) {
            combat::net_send_unit_death(announcements, unit, 0);
        });
        break;
    }
    case Action::take_units:
        take_units(seat, action, hooks);
        break;
    case Action::first_hit:
        hit_units(seat, action, first_hit_kind, hooks);
        break;
    case Action::second_hit:
        hit_units(seat, action, second_hit_kind, hooks);
        break;
    case Action::show_clock:
        required(hooks.show_clock, "scenario clock")(hooks.context);
        break;
    case Action::message:
        say(seat, first, text_of(action), hooks);
        break;
    case Action::rest_rule:
        rule.mark = 0;
        break;
    case Action::move_units:
        move_units(seat, action, hooks);
        break;
    case Action::stop_mana:
        if (auto* pool = pool_of(seat, hooks))
            pool->gate = static_cast<float>(first);
        break;
    case Action::set_mana:
        if (auto* pool = pool_of(seat, hooks))
            pool->level = static_cast<float>(first);
        break;
    case Action::add_mana:
        if (auto* pool = pool_of(seat, hooks)) {
            pool->level = static_cast<float>(static_cast<double>(first) + pool->level);
            pool->total += first;
        }
        break;
    case Action::subtract_mana:
        if (auto* pool = pool_of(seat, hooks))
            pool->level = static_cast<float>(static_cast<double>(pool->level) - first);
        break;
    case Action::let_mana_flow:
        if (auto* pool = pool_of(seat, hooks))
            pool->gate = 0;
        break;
    case Action::allies_win:
        finish_others(seat, true, true, hooks);
        finish_own(seat, true, hooks);
        break;
    case Action::enemies_win:
        finish_others(seat, false, true, hooks);
        break;
    case Action::enemies_lose:
        finish_others(seat, false, false, hooks);
        break;
    case Action::message_with_variable:
        if (const auto* variable = find_variable(seat, action.mark))
            say(seat, first, with_number(text_of(action), variable->value).view(), hooks);
        break;
    case Action::place_monarch:
        place_monarch(seat, hooks);
        break;
    }
}

void sim_run_scenario_rule(
    const ScenarioScript& cart,
    map::AreaLoadRecord& seat,
    map::PackedPair& rule,
    const ScenarioRuleHooks& hooks
) {
    constexpr int32_t condition_bytes = sizeof(map::PackedRule);
    constexpr int32_t action_bytes = sizeof(map::TypedField);
    if (rule.mark == 0)
        return;
    const auto in_store = [](int32_t end, int32_t bytes, std::size_t size) {
        return end >= 0 && static_cast<std::size_t>(end / bytes) <= size;
    };
    if (!in_store(rule.rule_end, condition_bytes, hooks.conditions.size()) ||
        !in_store(rule.field_end, action_bytes, hooks.actions.size()))
        not_implemented("scenario rule store");
    for (int32_t at = rule.rule_begin; at < rule.rule_end; at += condition_bytes) {
        const auto condition = std::bit_cast<PackedCondition>(
            hooks.conditions[static_cast<std::size_t>(at / condition_bytes)]
        );
        if (!sim_test_scenario_condition(cart, seat, condition, hooks))
            return;
    }
    for (int32_t at = rule.field_begin; at < rule.field_end; at += action_bytes)
        sim_run_scenario_action(
            seat, rule, hooks.actions[static_cast<std::size_t>(at / action_bytes)], hooks
        );
}

void sim_run_scenario(ScenarioScript& cart, const ScenarioRuleHooks& hooks) {
    const uint32_t second = game_of(hooks).sim_tick / ticks_per_second;
    if (cart.last_second >= second && !cart.starting)
        return;
    cart.last_second = second;
    const std::span seats(cart.areas, static_cast<std::size_t>(cart.area_count));
    for (auto& seat : seats) {
        for (auto& counter :
             std::span(seat.counters).first(static_cast<std::size_t>(seat.counter_count))) {
            const uint32_t step = counter.counts_up ? 1U : ~0U;
            counter.value = static_cast<int32_t>(static_cast<uint32_t>(counter.value) + step);
        }
    }
    for (auto& seat : seats) {
        if (rule_player(seat, hooks).defeated)
            continue;
        if (cart.starting)
            seat.head.starting = 1;
        for (int32_t i = 0; i < seat.packed_count; ++i)
            sim_run_scenario_rule(cart, seat, seat.packed[i], hooks);
        seat.head.starting = 0;
    }
}

} // namespace oa::kingdoms::sim::scenario
