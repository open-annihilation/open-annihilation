// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The player walk, the timed effects on one unit, and the shutdown step.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/core/combat.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <limits>
#include <optional>

namespace oa::kingdoms::sim::core {
namespace walk {
namespace {

constexpr int32_t k_shift_key = 0x198;
constexpr uint32_t k_sample_period = 30;
constexpr uint32_t k_heal_tick_mask = 7;
constexpr double k_heal_ticks = k_heal_tick_mask + 1;
constexpr uint8_t computer_status = 2;
constexpr int32_t k_whole_percent = 100;
constexpr int32_t k_saved_cell_cap = 10;
constexpr uint8_t k_track_full_step = 14;
constexpr uint8_t k_track_empty_step = 0xfe;
constexpr uint16_t k_feature_direct_limit = 0xfffa;
constexpr uint16_t k_feature_continuation = 0xfffe;
constexpr int32_t k_water_kind = 13;
constexpr int32_t k_mark_open = 1;
constexpr int32_t k_mark_script = 0x1a;
constexpr int32_t k_mark_orders = 0x13;
constexpr int32_t k_mark_build = 0x24;
constexpr int32_t k_mark_flyers = 0x1c;
constexpr int32_t k_mark_weapons = 0x20;
constexpr int32_t k_mark_shutdown = 0x25;
constexpr int32_t k_mark_motion = 0x26;
constexpr double k_thirtieth = 0.03333333;
constexpr float k_decay_step = 0.03f;
constexpr float k_sequence_scale = 8.0f;

static_assert(std::bit_cast<uint64_t>(k_thirtieth) == 0x3fa11110f46efd39ull);
static_assert(std::bit_cast<uint64_t>(k_thirtieth* k_heal_ticks) == 0x3fd11110f46efd39ull);
static_assert(std::bit_cast<uint32_t>(k_decay_step) == 0x3cf5c28fu);
static_assert(k_feature_direct_limit == sim::map::feature_index_limit);
static_assert(k_feature_continuation == sim::map::feature_continuation);

template <class Fn>
Fn need(Fn call, const char* name) {
    if (call == nullptr)
        not_implemented(name);
    return call;
}

template <class T>
T* seen(RecordKind kind, oa_ref32 slot, const WalkHooks& hooks) {
    if (slot == 0)
        return nullptr;
    return static_cast<T*>(need(hooks.record_at, "record_at")(hooks.context, kind, slot));
}

template <class T>
T& need_record(RecordKind kind, oa_ref32 slot, const WalkHooks& hooks, const char* name) {
    T* record = seen<T>(kind, slot, hooks);
    if (record == nullptr)
        not_implemented(name);
    return *record;
}

/// The rules of the match's standard hacks, each off unless a profile turns it on.
const oa::data::match_rules::MatchRules& rules_of(const WalkHooks& hooks) {
    return hooks.rules != nullptr ? *hooks.rules : oa::data::match_rules::baseline_match_rules;
}

const KingdomsUnitDef& definition_of(const KingdomsUnit& unit, const WalkHooks& hooks) {
    return need_record<const KingdomsUnitDef>(
        RecordKind::definition, unit.def, hooks, "unit definition"
    );
}

ScriptMachine& machine_of(KingdomsUnit& unit, const WalkHooks& hooks) {
    return need_record<ScriptMachine>(
        RecordKind::model, unit.script_machine, hooks, "script machine"
    );
}

/// True when `value` is neither below nor above zero: zero of either sign, or
/// a value that is not a number. The game's zero tests treat an unordered
/// compare as equal.
bool compares_as_zero(float value) {
    return !(value < 0.0f) && !(value > 0.0f);
}

template <class T>
T& need_world(T* part, const char* name) {
    if (part == nullptr)
        not_implemented(name);
    return *part;
}

int32_t countdown_of(const KingdomsUnit& unit) {
    return static_cast<int32_t>(unit.occupy_follow);
}

void store_countdown(KingdomsUnit& unit, int32_t value) {
    unit.occupy_follow = static_cast<uint32_t>(value);
}

uint8_t attach_count(const KingdomsUnit& unit) {
    return unit.attach_extra;
}

void store_attach(KingdomsUnit& unit, uint8_t value) {
    unit.attach_extra = value;
}

uint8_t saved_cell_byte(const KingdomsUnit& unit) {
    return static_cast<uint8_t>(unit.stage);
}

void store_saved_cell(KingdomsUnit& unit, uint8_t value) {
    unit.stage = static_cast<int8_t>(value);
}

bool seat_in_play(const KingdomsPlayer& player) {
    if (player.occupied == 0)
        return false;
    if (player.status != 1 && player.status != 2 && player.status != 3)
        return false;
    return player.index != OA_KINGDOMS_PLAYER_COUNT;
}

bool seat_commanded(const KingdomsPlayer& player) {
    return player.occupied != 0 && (player.status == 1 || player.status == 2);
}

struct UnitRange {
    KingdomsUnit* begin = nullptr;
    KingdomsUnit* end = nullptr;
};

UnitRange unit_range(oa_ref32 begin, oa_ref32 end, const WalkHooks& hooks) {
    return UnitRange{
        seen<KingdomsUnit>(RecordKind::seat_index, begin, hooks),
        seen<KingdomsUnit>(RecordKind::seat_index, end, hooks)
    };
}

bool range_empty(const UnitRange& range) {
    return range.begin == nullptr || range.end == nullptr || range.begin > range.end;
}

template <class Fn>
void each_unit(const UnitRange& range, Fn&& body) {
    if (range_empty(range))
        return;
    for (KingdomsUnit* unit = range.begin;; ++unit) {
        body(*unit);
        if (unit == range.end)
            break;
    }
}

void mark(KingdomsGame& game, int32_t slot, const WalkHooks& hooks) {
    if (game.phase_timer.phase_marks == 0)
        return;
    need(hooks.phase_mark, "phase_mark")(hooks.context, game.phase_timer, slot);
}

void* script_of(KingdomsUnit& unit, const WalkHooks& hooks) {
    void* script = seen<void>(RecordKind::script, unit.script, hooks);
    if (script == nullptr)
        not_implemented("script");
    return script;
}

void tick_slot(oa_ref32 slot, const WalkHooks& hooks) {
    if (slot == 0)
        return;
    need(hooks.step_emitter, "step_emitter")(hooks.context, slot);
}

bool carrier_is_airbase(const KingdomsUnit& unit, const WalkHooks& hooks) {
    if (unit.carrier == 0)
        return true;
    const KingdomsUnit* carrier = seen<KingdomsUnit>(RecordKind::carrier, unit.carrier, hooks);
    if (carrier == nullptr)
        not_implemented("carrier");
    return (carrier->flags & OA_KINGDOMS_UNIT_AIRBASE) != 0;
}

bool selectable(const KingdomsUnit& unit, uint32_t flags, const WalkHooks& hooks) {
    if ((flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return false;
    if ((flags & excluded_mark) != 0)
        return false;
    if ((flags & selectable_mark) == 0)
        return false;
    if (!compares_as_zero(unit.build_remaining))
        return false;
    if (countdown_of(unit) != 0)
        return false;
    return carrier_is_airbase(unit, hooks);
}

bool finished_build(const KingdomsUnit& unit) {
    return compares_as_zero(unit.build_remaining);
}

void copy_scales(KingdomsUnit& unit) {
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return;
    unit.attack_work = unit.attack_scale;
    unit.armor_work = unit.armor_scale;
}

void scale_work(KingdomsUnit& unit, const WalkHooks& hooks) {
    const double attack = unit_strength_scale(unit, hooks);
    const double armor =
        rules_of(hooks).veterancy.model.enabled ? unit_armor_scale(unit, hooks) : attack;
    unit.attack_work = static_cast<float>(static_cast<double>(unit.attack_work) * attack);
    unit.armor_work = static_cast<float>(static_cast<double>(unit.armor_work) * armor);
}

void visit_adjust(
    KingdomsUnit& unit, KingdomsAdjust& adjust, AreaKind kind, const WalkHooks& hooks
) {
    if (adjust.radius == 0)
        return;
    const auto reach = static_cast<int32_t>(static_cast<uint32_t>(adjust.radius) << 16);
    AreaQuery query{};
    query.kind = kind;
    query.unit = &unit;
    query.adjust = &adjust;
    need(hooks.visit_area, "visit_area")(hooks.context, &unit.pos_x, reach, &query);
    if (kind != AreaKind::joy || query.found == 0)
        return;
    AreaQuery again{};
    again.kind = AreaKind::joy;
    again.unit = &unit;
    again.adjust = &adjust;
    again.mode = 1;
    again.found = query.found;
    need(hooks.visit_area, "visit_area")(hooks.context, &unit.pos_x, reach, &again);
}

const KingdomsFeature*
feature_of(const KingdomsGame& game, uint16_t index, const WalkHooks& hooks) {
    auto* defs = seen<KingdomsFeature>(RecordKind::features, game.feature_defs, hooks);
    if (defs == nullptr)
        return nullptr;
    return defs + index;
}

const KingdomsFeature*
sacred_feature(const KingdomsGame& game, const sim::map::MapPlot& plot, const WalkHooks& hooks) {
    if (plot.feature < k_feature_direct_limit) {
        if (static_cast<int32_t>(plot.feature) >= game.feature_def_count)
            return nullptr;
        return feature_of(game, plot.feature, hooks);
    }
    if (plot.feature != k_feature_continuation)
        return nullptr;
    const int step =
        static_cast<int>(plot.back_z) * game.map_tiles_x + static_cast<int>(plot.back_x);
    const sim::map::MapPlot* anchor = &plot - step;
    if (anchor->feature >= k_feature_direct_limit)
        return nullptr;
    return feature_of(game, anchor->feature, hooks);
}

float scan_income(
    KingdomsGame& game,
    KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    float income,
    const WalkHooks& hooks
) {
    if ((def.capability_flags & OA_KINGDOMS_CAP_YARD_SOLID) == 0)
        return income + def.mogrium_income;
    if (unit.footprint_x <= 0)
        return income;
    const KingdomsFeature* remembered = nullptr;
    int32_t count = 0;
    for (int32_t x = 0; x < unit.footprint_x; ++x) {
        if (unit.footprint_z <= 0)
            continue;
        for (int32_t z = 0; z < unit.footprint_z; ++z) {
            const int32_t cell_x = static_cast<int32_t>(unit.cell[0]) + x;
            const int32_t cell_z = static_cast<int32_t>(unit.cell[1]) + z;
            const sim::map::MapPlot* plot =
                sim::map::map_plot_cell(game, hooks.world.plots, cell_x, cell_z);
            if (plot == nullptr)
                continue;
            const KingdomsFeature* feature = sacred_feature(game, *plot, hooks);
            if (feature == nullptr || !(feature->sacred_site > 0.0f))
                continue;
            remembered = feature;
            ++count;
        }
    }
    if (remembered == nullptr)
        return income;
    const auto width = static_cast<int32_t>(static_cast<int16_t>(remembered->footprint_x));
    const auto depth = static_cast<int32_t>(static_cast<int16_t>(remembered->footprint_z));
    if (count < width * depth)
        return income;
    const double added =
        static_cast<double>(def.mogrium_income) * static_cast<double>(remembered->sacred_site);
    return static_cast<float>(static_cast<double>(income) + added);
}

void update_pool(
    KingdomsPlayer& player,
    float income,
    float storage,
    float worker_product,
    const WalkHooks& hooks
) {
    auto& pool = need_record<KingdomsPlayerPool>(
        RecordKind::pool, player.float_object, hooks, "player pool"
    );
    if (pool.gate > 0.0f)
        income = 0.0f;
    const auto& multipliers = rules_of(hooks).ai.income_multipliers;
    if (multipliers.enabled && player.status == computer_status)
        income = static_cast<float>(income * multipliers.production[0]);
    const double product = static_cast<double>(income) * k_thirtieth;
    pool.level = static_cast<float>(static_cast<double>(pool.level) + product);
    pool.total = pool.total + product;
    pool.produced = static_cast<float>(static_cast<double>(pool.produced) + product);
    if (storage > 0.0f)
        pool.cap = storage;
    else
        pool.cap = 1.0f;
    const double scaled = static_cast<double>(worker_product) * k_thirtieth;
    const float level = pool.level;
    if (scaled > static_cast<double>(level))
        pool.ratio = static_cast<float>(static_cast<double>(level) / scaled);
    else
        pool.ratio = 1.0f;
}

void accumulate_unit(
    KingdomsGame& game,
    KingdomsUnit& unit,
    float& income,
    float& storage,
    float& worker_product,
    const WalkHooks& hooks
) {
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return;
    if ((unit.flags & excluded_mark) != 0)
        return;
    if (!finished_build(unit))
        return;
    scale_work(unit, hooks);
    const KingdomsUnitDef& def = definition_of(unit, hooks);
    visit_adjust(unit, const_cast<KingdomsAdjust&>(def.adjust_armor), AreaKind::armor, hooks);
    visit_adjust(unit, const_cast<KingdomsAdjust&>(def.adjust_attack), AreaKind::attack, hooks);
    if (game.sim_tick % k_sample_period == 0)
        visit_adjust(unit, const_cast<KingdomsAdjust&>(def.adjust_joy), AreaKind::joy, hooks);
    income = scan_income(game, unit, def, income, hooks);
    storage = storage + def.mogrium_storage;
    if ((unit.activity & worker_activity) == 0)
        return;
    KingdomsUnit* target = need(hooks.worker_target, "worker_target")(hooks.context, unit);
    if (target == nullptr)
        return;
    const KingdomsUnitDef& other = definition_of(*target, hooks);
    const double product = static_cast<double>(def.worker_time) *
                           static_cast<double>(other.build_rate) *
                           static_cast<double>(other.build_cost);
    worker_product = static_cast<float>(static_cast<double>(worker_product) + product);
}

void sample_percent(KingdomsUnit& unit, const WalkHooks& hooks) {
    const KingdomsUnitDef& def = definition_of(unit, hooks);
    if (def.max_damage == 0)
        not_implemented("max damage");
    const auto widened = static_cast<int32_t>(unit.health);
    const auto product = static_cast<uint32_t>(widened) * 100u;
    auto percent = static_cast<int32_t>(product / def.max_damage);
    if (percent < 0)
        percent = 0;
    else if (percent > k_whole_percent)
        percent = k_whole_percent;
    const uint8_t previous = unit.place_mark_a;
    unit.place_mark_a = static_cast<uint8_t>(percent);
    unit.place_mark_b = previous;
}

void drop_selection(KingdomsUnit& unit, const WalkHooks& hooks) {
    const uint32_t flags = unit.flags;
    if ((flags & selected_mark) == 0)
        return;
    if (selectable(unit, flags, hooks))
        return;
    // orders.factory-prequeue keeps a factory selected while it is built.
    if (hooks.world.rules.rules().orders.factory_prequeue.enabled &&
        orders::seat_selection::unfinished_factory(unit, definition_of(unit, hooks)))
        return;
    unit.flags = flags & ~selected_mark;
}

/// The tick bits that hold a unit's next regeneration back.
uint32_t heal_tick_mask(
    const KingdomsUnitDef& def, const oa::data::match_rules::RepairHealtimeSelfHeal& rule
) {
    using oa::data::match_rules::RepairHealtimeSelfHealCadence;
    constexpr uint32_t byte_mask = 0xffu;
    if (!rule.enabled || rule.cadence != RepairHealtimeSelfHealCadence::healtime_mask)
        return k_heal_tick_mask;
    return static_cast<uint32_t>(oa::base::game_math::truncate_low32(def.heal_time)) & byte_mask;
}

/// Gives a unit its heal time as hit points a second, eight ticks at a time.
void regenerate_points(
    const KingdomsGame& game,
    KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    const oa::data::match_rules::RepairHealPerSecond& rule,
    const WalkHooks& hooks
) {
    if ((game.sim_tick & k_heal_tick_mask) != 0 || !(def.heal_time > 0.0f) || unit.health <= 0)
        return;
    // Both the points and the armor are kept in 1/65536.
    constexpr double whole = 65536.0;
    const double worth = rule.scaled_by_armour ? def.damage_modifier : whole;
    const double points = std::min(
        static_cast<double>(def.heal_time) * (k_thirtieth * k_heal_ticks) * worth,
        static_cast<double>(std::numeric_limits<int16_t>::max()) * whole
    );
    need(hooks.restore_health, "restore_health")(
        hooks.context, unit, oa::base::game_math::truncate_low32(points)
    );
}

void heal_unit(
    KingdomsGame& game, KingdomsUnit& unit, const KingdomsUnitDef& def, const WalkHooks& hooks
) {
    if (compares_as_zero(def.heal_time))
        return;
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return;
    if ((unit.flags & excluded_mark) != 0)
        return;
    if (!finished_build(unit))
        return;
    const auto health = static_cast<uint32_t>(static_cast<int32_t>(unit.health));
    if (health >= def.max_damage)
        return;
    const auto& repair = rules_of(hooks).repair;
    if (repair.heal_per_second.enabled) {
        regenerate_points(game, unit, def, repair.heal_per_second, hooks);
        return;
    }
    const auto& paced = repair.healtime_self_heal;
    if ((game.sim_tick & heal_tick_mask(def, paced)) != 0)
        return;
    double amount = static_cast<double>(def.heal_time) * (k_thirtieth * k_heal_ticks);
    if (paced.enabled)
        amount *= paced.work_multiplier;
    const auto stored = static_cast<float>(amount);
    need(hooks.apply_damage, "apply_damage")(hooks.context, unit, unit, stored, 0);
}

void water_hit(
    KingdomsGame& game, KingdomsUnit& unit, const KingdomsUnitDef& def, const WalkHooks& hooks
) {
    const MissionWater water = need(hooks.mission_water, "mission_water")(hooks.context, game);
    if (water.gate == 0 || water.argument == 0)
        return;
    if (game.sim_tick % k_sample_period != 0)
        return;
    const auto high = static_cast<int16_t>(static_cast<uint32_t>(unit.pos_y) >> 16);
    const auto sea = static_cast<int16_t>(game.sea_level);
    if (high > sea)
        return;
    if ((def.trait_flags & OA_KINGDOMS_TRAIT_CAN_HOVER) != 0)
        return;
    need(hooks.water_hit, "water_hit")(hooks.context, 0, unit, water.argument, k_water_kind, 0);
}

void place_god(KingdomsGame& game, KingdomsUnit& unit, const WalkHooks& hooks) {
    const KingdomsUnitDef& def = definition_of(unit, hooks);
    if ((def.special_flags & OA_KINGDOMS_SPECIAL_ATTRACTS_GODS) == 0)
        return;
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return;
    if ((unit.flags & excluded_mark) != 0)
        return;
    if (!finished_build(unit))
        return;
    const uint32_t willing = need(hooks.god_willing, "god_willing")(hooks.context, unit.seat_byte);
    if ((willing & 0xffu) == 0)
        return;
    auto& seat = need_record<KingdomsPlayer>(RecordKind::player, unit.seat, hooks, "unit seat");
    auto& info = need_record<KingdomsPlayerInfo>(
        RecordKind::player_info, seat.player_info, hooks, "player info"
    );
    const uint8_t side = need(hooks.side_byte, "side_byte")(hooks.context, info);
    const uint32_t id = need(hooks.side_unit, "side_unit")(hooks.context, game, side);
    if ((id & 0xffffu) == 0)
        return;
    auto* defs = seen<KingdomsUnitDef>(RecordKind::definitions, game.unit_defs, hooks);
    if (defs == nullptr)
        not_implemented("unit definitions");
    const KingdomsUnitDef& spawned = defs[id & 0xffffu];
    const CellPair cell =
        need(hooks.god_cell, "god_cell")(hooks.context, spawned, unit.cell[0], unit.cell[1]);
    const int32_t across = spawned.footprint_x;
    const int32_t along = spawned.footprint_z;
    const auto x = static_cast<int32_t>(
        static_cast<uint32_t>(across + static_cast<int32_t>(cell.x) * 2) << 19
    );
    const auto z =
        static_cast<int32_t>(static_cast<uint32_t>(along + static_cast<int32_t>(cell.z) * 2) << 19);
    units::UnitEnv& env = need_world(hooks.world.units, "unit environment");
    (void)units::sim_place_unit(env, unit.seat_byte, id, x, 0, z, 1, 1, 0, 0, 1);
}

void run_shift(KingdomsUnit& unit, ScriptMachine& machine, const WalkHooks& hooks) {
    const int32_t held = need(hooks.key_held, "key_held")(hooks.context, k_shift_key);
    if (held == 0) {
        machine.ring_radius = 0;
        machine.ring.sequence = 0;
        return;
    }
    if (machine.ring.sequence == 0)
        return;
    need(hooks.step_sequence, "step_sequence")(hooks.context, machine.ring);
    const KingdomsUnitDef& def = definition_of(unit, hooks);
    const auto& range =
        need_world(need(hooks.show_range, "show_range")(hooks.context, def), "show range");
    const double sum =
        static_cast<double>(range.adjustment) * static_cast<double>(k_sequence_scale) +
        static_cast<double>(machine.ring_radius);
    machine.ring_radius = oa::base::game_math::truncate_low32(sum);
    if (range.radius < machine.ring_radius)
        machine.ring_radius = 0;
}

void step_one_live(
    KingdomsGame& game, KingdomsPlayer& player, KingdomsUnit& unit, const WalkHooks& hooks
) {
    ++game.alive_count;
    const uint32_t flags = unit.flags;
    if ((flags & OA_KINGDOMS_UNIT_DYING) != 0) {
        if ((flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (flags & excluded_mark) != 0) {
            if ((flags & shutdown_mark) != 0)
                units::sim_remove_unit(need_world(hooks.world.units, "unit environment"), unit);
            else
                sim_step_flagged_unit(game, unit, hooks);
            return;
        }
        unit.flags = flags & ~OA_KINGDOMS_UNIT_DYING;
    }
    mark(game, k_mark_open, hooks);
    need(hooks.start_wind_change, "start_wind_change")(hooks.context, unit);
    mark(game, k_mark_build, hooks);
    if (seat_commanded(player))
        need(hooks.step_weapons, "step_weapons")(hooks.context, unit);
    mark(game, k_mark_orders, hooks);
    sim_apply_unit_effects(game, unit, hooks);
}

void adjust_flyer_byte(KingdomsUnit& unit) {
    auto held = static_cast<int8_t>(saved_cell_byte(unit));
    if (held > k_saved_cell_cap)
        held = static_cast<int8_t>(k_saved_cell_cap);
    uint8_t bits = static_cast<uint8_t>(held);
    if (unit.track_count == -1)
        bits = static_cast<uint8_t>(bits + k_track_full_step);
    else if (unit.track_count == 0)
        bits = static_cast<uint8_t>(bits + k_track_empty_step);
    else
        bits = static_cast<uint8_t>(bits + static_cast<uint8_t>(unit.track_count));
    if (static_cast<int8_t>(bits) < 0)
        bits = 0;
    store_saved_cell(unit, bits);
}

bool live_flyer(const KingdomsUnit& unit, const WalkHooks& hooks) {
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return false;
    const KingdomsUnitDef& def = definition_of(unit, hooks);
    return (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
}

void refresh(KingdomsGame& game, const WalkHooks& hooks) {
    if ((game.refresh_gate & OA_KINGDOMS_REFRESH_GATE_BIT) == 0)
        return;
    if (need(hooks.key_held, "key_held")(hooks.context, k_shift_key) != 0)
        return;
    game.refresh_timer = static_cast<int16_t>(game.refresh_timer - 1);
    if (game.refresh_timer > 0)
        return;
    game.refresh_timer = OA_KINGDOMS_REFRESH_TIMER_RESET;
    advance_selection(game, hooks);
    need(hooks.refresh_ui, "refresh_ui")(hooks.context, 0);
}

} // namespace

void step_motion(
    KingdomsGame& game, KingdomsUnit& unit, const KingdomsUnitDef& def, const WalkHooks& hooks
) {
    auto& motion =
        need_record<movement::Motion>(RecordKind::motion, unit.motion, hooks, "unit motion");
    const auto links = motion_links(unit, def, &motion, hooks);
    movement::LiveNavigator navigator{};
    navigator.object = seen<void>(RecordKind::navigator, motion.navigator, hooks);
    const WalkWorld& world = hooks.world;
    movement::sim_step_motion(
        motion,
        unit,
        game,
        links,
        navigator,
        world.motion,
        world.ground,
        world.scripts,
        world.motion_plots,
        world.map_world,
        world.footprint
    );
}

void settle_unit(
    KingdomsGame& game, KingdomsUnit& unit, const KingdomsUnitDef& def, const WalkHooks& hooks
) {
    const auto& world = hooks.world;
    sim::map::map_settle_placed_height(game, world.plots, unit, def, world.settle);
}

movement::UnitLinks motion_links(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    const movement::Motion* motion,
    const WalkHooks& hooks
) {
    movement::UnitLinks links{};
    links.definition = &def;
    links.seat = seen<KingdomsPlayer>(RecordKind::player, unit.seat, hooks);
    links.carrier = seen<KingdomsUnit>(RecordKind::carrier, unit.carrier, hooks);
    links.motion = motion;
    if (links.carrier != nullptr)
        links.carrier_motion =
            seen<movement::Motion>(RecordKind::motion, links.carrier->motion, hooks);
    return links;
}

namespace {

/// What a unit's levels are worth: one plus `step` for each level, up to `limit` levels.
double level_scale(
    const KingdomsUnit& unit, const WalkHooks& hooks, double step, std::optional<int32_t> limit
) {
    const KingdomsUnitDef& def = definition_of(unit, hooks);
    if ((def.special_flags & OA_KINGDOMS_SPECIAL_NO_VETERAN) != 0)
        return 1.0;
    if (compares_as_zero(unit.level_override)) {
        int32_t level = need(hooks.veteran_level, "veteran_level")(hooks.context, unit);
        if (limit)
            level = std::min(level, *limit);
        return static_cast<double>(level) * step + 1.0;
    }
    return static_cast<double>(unit.level_override);
}

/// A step the hack gives in percent, rounded as the game keeps its own tenth.
float step_of(int32_t percent) {
    constexpr float whole = 100.0f;
    return static_cast<float>(percent) / whole;
}

} // namespace

double unit_strength_scale(const KingdomsUnit& unit, const WalkHooks& hooks) {
    const auto& model = rules_of(hooks).veterancy.model;
    if (!model.enabled)
        return level_scale(unit, hooks, hooks.veteran_step, std::nullopt);
    return level_scale(unit, hooks, step_of(model.damage_dealt_per_level), model.damage_dealt_cap);
}

double unit_armor_scale(const KingdomsUnit& unit, const WalkHooks& hooks) {
    const auto& model = rules_of(hooks).veterancy.model;
    if (!model.enabled)
        return unit_strength_scale(unit, hooks);
    return level_scale(unit, hooks, step_of(model.damage_taken_per_level), model.damage_taken_cap);
}

int32_t clear_selected_units(KingdomsGame& game, const WalkHooks& hooks) {
    int32_t count = 0;
    auto* unit = seen<KingdomsUnit>(RecordKind::unit_position, game.unit_array_begin, hooks);
    auto* end = seen<KingdomsUnit>(RecordKind::unit_position, game.unit_array_end, hooks);
    if (unit == nullptr || end == nullptr || unit > end)
        return 0;
    for (;;) {
        if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) != 0) {
            if ((unit->flags & selected_mark) != 0)
                ++count;
            unit->flags &= ~selection_marks;
        }
        end = seen<KingdomsUnit>(RecordKind::unit_position, game.unit_array_end, hooks);
        ++unit;
        if (end == nullptr || unit > end)
            break;
    }
    return count;
}

void advance_selection(KingdomsGame& game, const WalkHooks& hooks) {
    if (game.periodic_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("periodic seat");
    KingdomsPlayer& player = game.players[game.periodic_seat];
    UnitRange range = unit_range(player.units_begin, player.units_end, hooks);
    KingdomsUnit* first = nullptr;
    KingdomsUnit* unit = range.begin;
    if (!range_empty(range)) {
        for (;;) {
            const uint32_t flags = unit->flags;
            if (selectable(*unit, flags, hooks)) {
                if (first == nullptr)
                    first = unit;
                if ((flags & selected_mark) != 0) {
                    (void)clear_selected_units(game, hooks);
                    break;
                }
            }
            ++unit;
            if (unit > range.end)
                break;
        }
    }
    if (first == nullptr) {
        need(hooks.show_desktop, "show_desktop")(hooks.context);
        return;
    }
    // The second walk starts one unit after the first walk stopped. When the
    // first walk ran to the end, that extra step keeps the second walk from
    // running, and the first selectable unit is selected.
    range.end = seen<KingdomsUnit>(RecordKind::seat_index, player.units_end, hooks);
    ++unit;
    if (range.end == nullptr || unit > range.end) {
        first->flags |= selected_mark;
        need(hooks.show_desktop, "show_desktop")(hooks.context);
        return;
    }
    for (;;) {
        const uint32_t flags = unit->flags;
        if (selectable(*unit, flags, hooks)) {
            unit->flags = flags | selected_mark;
            need(hooks.show_desktop, "show_desktop")(hooks.context);
            return;
        }
        ++unit;
        if (unit > range.end)
            break;
    }
    first->flags |= selected_mark;
    need(hooks.show_desktop, "show_desktop")(hooks.context);
}

void sim_apply_unit_effects(KingdomsGame& game, KingdomsUnit& unit, const WalkHooks& hooks) {
    if (unit.script != 0) {
        mark(game, k_mark_open, hooks);
        need(hooks.step_script, "step_script")(hooks.context, script_of(unit, hooks), 1);
        mark(game, k_mark_script, hooks);
    }
    need(hooks.present_unit, "present_unit")(hooks.context, unit);
    const uint8_t attached = attach_count(unit);
    if (attached != 0)
        store_attach(unit, static_cast<uint8_t>(attached - 1));
    const int32_t countdown = countdown_of(unit);
    if (countdown != 0)
        store_countdown(unit, countdown - 1);
    mark(game, k_mark_open, hooks);
    ScriptMachine& machine = machine_of(unit, hooks);
    tick_slot(machine.build_emitter, hooks);
    tick_slot(machine.wake_emitter, hooks);
    tick_slot(machine.smoke_emitter, hooks);
    tick_slot(machine.spray_emitter, hooks);
    tick_slot(machine.damage_flame_emitter, hooks);
    if (machine.foreground.sequence != 0)
        need(hooks.step_sequence, "step_sequence")(hooks.context, machine.foreground);
    if (machine.background.sequence != 0)
        need(hooks.step_sequence, "step_sequence")(hooks.context, machine.background);
    run_shift(unit, machine, hooks);
    mark(game, k_mark_shutdown, hooks);
    drop_selection(unit, hooks);
    if (game.sim_tick % k_sample_period == 0)
        sample_percent(unit, hooks);
    KingdomsPlayer* seat = seen<KingdomsPlayer>(RecordKind::player, unit.seat, hooks);
    if (seat == nullptr || !seat_commanded(*seat)) {
        if ((unit.flags & excluded_mark) != 0)
            need(hooks.announce_death, "announce_death")(hooks.context, unit, unit.credit_state);
        return;
    }
    const KingdomsUnitDef& def = definition_of(unit, hooks);
    water_hit(game, unit, def, hooks);
    heal_unit(game, unit, def, hooks);
    const WalkWorld& world = hooks.world;
    commands::sim_tick_mana_and_cloak(unit, def, game, world.activity);
    mark(game, k_mark_open, hooks);
    orders::OrderPieceEnv& order_env = need_world(world.orders, "order environment");
    orders::sim_step_order(unit, order_env);
    orders::sim_step_queued_pieces(unit, order_env);
    mark(game, k_mark_weapons, hooks);
    if (unit.motion != 0) {
        step_motion(game, unit, def, hooks);
        settle_unit(game, unit, def, hooks);
        mark(game, k_mark_motion, hooks);
    }
    place_god(game, unit, hooks);
    if ((unit.flags & excluded_mark) != 0)
        need(hooks.announce_death, "announce_death")(hooks.context, unit, unit.credit_state);
}

void sim_step_flagged_unit(KingdomsGame& game, KingdomsUnit& unit, const WalkHooks& hooks) {
    if (unit.script != 0) {
        ScriptMachine& early = machine_of(unit, hooks);
        if (early.silhouette == 0) {
            mark(game, k_mark_open, hooks);
            need(hooks.step_script, "step_script")(hooks.context, script_of(unit, hooks), 1);
            mark(game, k_mark_script, hooks);
        }
    }
    mark(game, k_mark_open, hooks);
    ScriptMachine& machine = machine_of(unit, hooks);
    tick_slot(machine.wake_emitter, hooks);
    tick_slot(machine.smoke_emitter, hooks);
    tick_slot(machine.spray_emitter, hooks);
    tick_slot(machine.damage_flame_emitter, hooks);
    if (machine.silhouette != 0) {
        machine.opacity = machine.opacity - k_decay_step;
        if (!(machine.opacity > 0.0f)) {
            machine.opacity = 0.0f;
            unit.flags |= shutdown_mark;
        }
    }
    mark(game, k_mark_shutdown, hooks);
    unit.flags &= ~selected_mark;
}

void sim_step_units_and_send_state(KingdomsGame& game, const WalkHooks& hooks) {
    game.alive_count = 0;
    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        KingdomsPlayer& player = game.players[seat];
        if (!seat_in_play(player))
            continue;
        each_unit(unit_range(player.units_begin, player.units_end, hooks), copy_scales);
    }
    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        KingdomsPlayer& player = game.players[seat];
        if (!seat_in_play(player))
            continue;
        float income = 0.0f;
        float storage = 0.0f;
        float worker_product = 0.0f;
        each_unit(unit_range(player.units_begin, player.units_end, hooks), [&](KingdomsUnit& unit) {
            accumulate_unit(game, unit, income, storage, worker_product, hooks);
        });
        update_pool(player, income, storage, worker_product, hooks);
    }
    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        KingdomsPlayer& player = game.players[seat];
        if (!seat_in_play(player))
            continue;
        each_unit(unit_range(player.units_begin, player.units_end, hooks), [&](KingdomsUnit& unit) {
            if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
                return;
            step_one_live(game, player, unit, hooks);
        });
        if ((game.send_enable & OA_KINGDOMS_SEND_ENABLE) != 0 && seat_commanded(player))
            need(hooks.send_state, "send_state")(hooks.context, player);
    }
    mark(game, k_mark_open, hooks);
    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        KingdomsPlayer& player = game.players[seat];
        if (!seat_in_play(player))
            continue;
        each_unit(unit_range(player.units_begin, player.units_end, hooks), [&](KingdomsUnit& unit) {
            if (!live_flyer(unit, hooks))
                return;
            movement::sim_step_flyers_first(
                unit, game, true, need_world(hooks.world.flyers, "flyer world")
            );
        });
    }
    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        KingdomsPlayer& player = game.players[seat];
        if (!seat_in_play(player))
            continue;
        each_unit(unit_range(player.units_begin, player.units_end, hooks), [&](KingdomsUnit& unit) {
            if (!live_flyer(unit, hooks))
                return;
            movement::sim_step_flyers_second(
                unit, game, need_world(hooks.world.flyers, "flyer world")
            );
        });
    }
    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        KingdomsPlayer& player = game.players[seat];
        if (!seat_in_play(player))
            continue;
        if (player.status != 1 && player.status != 2)
            continue;
        each_unit(unit_range(player.units_begin, player.units_end, hooks), [&](KingdomsUnit& unit) {
            if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
                return;
            if ((unit.flags & excluded_mark) != 0)
                return;
            if (!live_flyer(unit, hooks))
                return;
            adjust_flyer_byte(unit);
        });
    }
    mark(game, k_mark_flyers, hooks);
    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        KingdomsPlayer& player = game.players[seat];
        if (!seat_in_play(player))
            continue;
        auto& pool = need_record<KingdomsPlayerPool>(
            RecordKind::pool, player.float_object, hooks, "player pool"
        );
        need(hooks.step_pool, "step_pool")(hooks.context, pool);
    }
    refresh(game, hooks);
}

} // namespace walk
} // namespace oa::kingdoms::sim::core
