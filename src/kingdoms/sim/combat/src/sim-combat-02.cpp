// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Claiming shots, firing them, and stepping mind, stone and freeze shots.

#include "oa/kingdoms/sim/combat.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/rand15.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::kingdoms::sim::combat {

namespace {

constexpr int32_t k_shot_limit = ShotPool::capacity;
constexpr int32_t k_slot_count = 3;
constexpr int32_t k_label_count = 5;
constexpr int32_t k_percent_cap = 99;
constexpr int32_t k_level_bias = 16;
constexpr int32_t k_level_scale = 5;
constexpr int32_t k_percent_span = 100;
constexpr int32_t k_draw_divisor = 0x8000;
constexpr int32_t k_arm_bound = 15;
constexpr uint32_t k_arm_bias = 7;
constexpr int32_t k_arm_result = 6;
constexpr int32_t k_spread_bound = 40;
constexpr int32_t k_spread_across_bound = 10;
constexpr int32_t k_spread_center = 20;
constexpr int32_t k_spread_shift = 12;
constexpr int32_t k_spread_across_shift = 14;
constexpr int32_t k_spread_reach = 900;
constexpr uint32_t k_worker_bits = 0x39aec33eu;
constexpr uint64_t k_fifth_bits = 0x3fc999999999999aull;
constexpr uint64_t k_fifteen_bits = 0x3fc3333333333333ull;
constexpr uint64_t k_half_bits = 0x3fe0000000000000ull;
constexpr uint32_t k_owner_drop_shift = 12;
constexpr uint32_t k_occupy_mask = 3u;
constexpr uint32_t k_occupy_air = 2u;
constexpr uint32_t k_dirty_wide = 0x1000000u;
constexpr uint32_t k_dirty_slot0 = 0x200000u;
constexpr uint32_t k_dirty_slot1 = 0x400000u;
constexpr uint32_t k_dirty_slot2 = 0x800000u;
constexpr uint32_t k_dirty_primary = 0x10000u;
constexpr uint32_t k_dirty_other = 0x20000u;
constexpr uint32_t k_dirty_command = 0x40000u;
constexpr int32_t k_reload_thousand = 1000;
constexpr int32_t k_reload_divisor = 30;
constexpr int32_t k_stone_kind = 14;
constexpr int32_t k_freeze_kind = 15;
constexpr int32_t k_dispatch_mode = 1;
constexpr int32_t k_empty_count = 0;
constexpr uint32_t k_slot_index_mask = 3u;
constexpr uint32_t k_slot_flag_shift = 2;
constexpr uint32_t k_slot_keep_mask = 0xfffcu;
constexpr uint32_t k_slot_high_keep = 0xff07u;
constexpr int32_t k_bounce_bias = 3;
constexpr int32_t k_bounce_shift = 2;
constexpr uint32_t k_spread_skip_shift = 5;
constexpr uint32_t k_spread_picture_gate = 0x1ff00u;
constexpr uint32_t k_mark_primary_shift = 0;
constexpr uint32_t k_mark_pair_shift = 1;
constexpr uint32_t k_mark_bit2_shift = 2;
constexpr uint32_t k_mark_bit3_shift = 3;
constexpr uint32_t k_mark_bit4_shift = 4;
constexpr uint32_t k_mark_bit6_shift = 6;
constexpr uint32_t k_out_primary = 4u;
constexpr uint32_t k_out_pair_set = 0x20u;
constexpr uint32_t k_out_pair_clear = 0x10u;
constexpr uint32_t k_out_bit2 = 8u;
constexpr uint32_t k_out_bit3 = 2u;
constexpr uint32_t k_out_bit4 = 1u;
constexpr uint32_t k_out_bit6 = 0x40u;
constexpr uint32_t k_pic_shift_0 = 8;
constexpr uint32_t k_pic_shift_1 = 9;
constexpr uint32_t k_pic_shift_2 = 10;
constexpr uint32_t k_pic_shift_3 = 11;
constexpr uint32_t k_pic_shift_4 = 12;
constexpr uint32_t k_pic_shift_5 = 13;
constexpr uint32_t k_pic_shift_6 = 14;
constexpr uint32_t k_pic_shift_7 = 15;
constexpr uint32_t k_pic_shift_8 = 16;
constexpr int32_t k_pic_kind_0 = 0;
constexpr int32_t k_pic_kind_1 = 1;
constexpr int32_t k_pic_kind_2 = 2;
constexpr int32_t k_pic_kind_3 = 3;
constexpr int32_t k_pic_kind_4 = 4;
constexpr int32_t k_pic_kind_5 = 5;
constexpr int32_t k_pic_kind_6 = 6;
constexpr int32_t k_pic_kind_7 = 7;
constexpr int32_t k_pic_kind_8 = 8;
constexpr int32_t k_pic_extra_0 = 0;
constexpr int32_t k_pic_extra_1 = 1;
constexpr int32_t k_pic_extra_2 = 2;
constexpr int32_t k_pic_extra_3 = 2;
constexpr int32_t k_pic_extra_rest = -1;

constexpr const char* k_fire_weapon = "FireWeapon";
constexpr const char* k_max_reload = "SetMaxReloadTime";
constexpr const char* k_word_fire = "fire";
constexpr const char* k_word_joy = "joy";
constexpr const char* k_word_frozen = "frozen";
constexpr const char* k_word_blue = "bluefire";
constexpr const char* k_word_reload = "reloadtime";
constexpr const char* k_empty = "";

[[noreturn]] void missing(const char* name) noexcept {
    not_implemented(name);
}

template <typename Fn>
Fn need(Fn call, const char* name) noexcept {
    if (call == nullptr)
        missing(name);
    return call;
}

int32_t divide_draw(int32_t draw, int32_t span) noexcept {
    const auto product = static_cast<int64_t>(draw) * static_cast<int64_t>(span);
    return static_cast<int32_t>(product / k_draw_divisor);
}

int32_t wrapped_sum(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

int32_t wrapped_diff(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

/// The unit's live selection can differ from its definition after a switch.
oa_ref32 equipped_reference(const KingdomsUnit& unit, uint32_t slot) noexcept {
    const auto index = static_cast<uint8_t>(slot);
    if (index >= k_slot_count)
        missing("spell slot");
    return unit.weapons[index].weapon;
}

} // namespace

oa_ref32 slot_reference(const KingdomsUnitDef& def, uint32_t index) noexcept {
    if (index >= k_slot_count)
        missing("definition slot");
    const oa_ref32 refs[k_slot_count] = {def.weapon_1, def.weapon_2, def.weapon_3};
    return refs[index];
}

int32_t sim_spell_range(
    const WeaponTable& table, const KingdomsUnit& unit, uint32_t slot, SpellRange bound
) noexcept {
    const auto& spell = *need(weapon_from(table, equipped_reference(unit, slot)), "spell range");
    return bound == SpellRange::minimum ? spell.min_range : spell.range;
}

int32_t sim_slot_target_range(
    const Announcements& env, const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t slot
) {
    const auto ref = equipped_reference(unit, slot);
    if (!ref)
        return 0;
    const auto& shots = *need(env.units.shots, "shots");
    const auto& spell = *need(weapon_from(shots.weapons, ref), "slot weapon");
    const auto& calls = shots.calls;
    if (need(calls.weapon_damage, "weapon_damage")(calls.context, spell, target) <= 0)
        return 0;
    return need(env.calls.unit_range, "unit_range")(
        env.calls.context, spell.behavior, unit, target, spell
    );
}

bool sim_slot_inside_minimum_range(
    const WeaponTable& table, const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t slot
) noexcept {
    return sim_slot_point_inside_minimum_range(
        table, unit, {target.pos_x, target.pos_y, target.pos_z}, slot
    );
}

bool sim_slot_point_inside_minimum_range(
    const WeaponTable& table, const KingdomsUnit& unit, const map::CellPoint& point, uint32_t slot
) noexcept {
    const auto ref = equipped_reference(unit, slot);
    if (!ref)
        return true;
    const auto& spell = *need(weapon_from(table, ref), "slot weapon");
    return inside_minimum_range(unit, point, spell);
}

const KingdomsWeapon* weapon_from(const WeaponTable& table, oa_ref32 ref) noexcept {
    if (ref == 0 || table.items == nullptr || ref >= static_cast<oa_ref32>(table.count))
        return nullptr;
    return &table.items[ref];
}

namespace {

KingdomsShot* shot_from(ShotPool& pool, oa_ref32 ref) noexcept {
    if (ref == 0 || ref > static_cast<oa_ref32>(k_shot_limit))
        return nullptr;
    return &pool.shots[ref - 1];
}

oa_ref32 shot_ref(const ShotPool& pool, const KingdomsShot* shot) noexcept {
    if (shot == nullptr)
        return 0;
    const auto index = shot - pool.shots;
    if (index < 0 || index >= k_shot_limit)
        return 0;
    return static_cast<oa_ref32>(index) + 1;
}

bool owner_keeps_shot(const KingdomsUnit* owner) noexcept {
    if (owner == nullptr)
        return false;
    if ((owner->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return false;
    return (owner->flags & (1u << k_owner_drop_shift)) == 0;
}

KingdomsUnit* indexed_unit(const UnitWindow& window, uint32_t index) noexcept {
    if (window.begin == nullptr || window.end == nullptr)
        return nullptr;
    if (index > static_cast<uint32_t>(window.end - window.begin))
        return nullptr;
    return window.begin + index;
}

bool in_window(const UnitWindow& window, const KingdomsUnit* unit) noexcept {
    return unit != nullptr && window.begin != nullptr && unit >= window.begin && unit <= window.end;
}

bool alive_in_window(const UnitWindow& window, const KingdomsUnit* unit) noexcept {
    return in_window(window, unit) && (unit->flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
}

void start_pictures(KingdomsShot& shot, const KingdomsWeapon& weapon, ShotEnv& env) {
    if (weapon.weapon_art != 0) {
        need(env.calls.start_art, "start_art")(
            env.calls.context, shot.weapon_art_state, weapon.weapon_art, 0
        );
    }
    if (weapon.shadow != 0) {
        need(env.calls.start_art, "start_art")(
            env.calls.context, shot.weapon_shadow_state, weapon.shadow, 0
        );
    }
}

void step_pictures(KingdomsShot& shot, const KingdomsWeapon& weapon, ShotEnv& env) {
    if (weapon.weapon_art != 0)
        need(env.calls.step_art, "step_art")(env.calls.context, shot.weapon_art_state);
    if (weapon.shadow != 0)
        need(env.calls.step_art, "step_art")(env.calls.context, shot.weapon_shadow_state);
}

bool advance_one(KingdomsShot& shot, const KingdomsWeapon& weapon, ShotEnv& env) {
    shot.spray_heading = static_cast<uint16_t>(shot.spray_heading + weapon.spin_pitch);
    shot.spray_base = static_cast<uint16_t>(shot.spray_base + weapon.spin_heading);
    shot.roll = static_cast<int16_t>(shot.roll + static_cast<int16_t>(weapon.spin_roll));
    shot.live_x = wrapped_sum(shot.live_x, shot.step_component_a);
    shot.live_y = wrapped_sum(shot.live_y, shot.step_y);
    shot.live_z = wrapped_sum(shot.live_z, shot.step_component_b);
    return sim_probe_shot_cell(shot, env) == 2;
}

void finish_flight(KingdomsShot& shot, const KingdomsWeapon& weapon, ShotEnv& env) {
    if (env.game == nullptr)
        missing("sim_tick");
    if (env.game->sim_tick >= shot.next_tick)
        need(env.calls.release_shot, "release_shot")(env.calls.context, shot);
    step_pictures(shot, weapon, env);
}

const KingdomsUnitDef* def_of(const ShotEnv& env, const KingdomsUnit& unit) noexcept {
    if (unit.def == 0 || env.definitions.items == nullptr ||
        unit.def >= static_cast<oa_ref32>(env.definitions.count))
        return nullptr;
    return &env.definitions.items[unit.def];
}

template <ShotHandler handler>
int32_t score_impact(void* context, KingdomsShot& shot, KingdomsUnit& unit, float scale) {
    return handler(shot, &unit, scale, *static_cast<ShotEnv*>(context));
}

void prepare_impact(void* context, KingdomsShot& shot) {
    auto& env = *static_cast<ShotEnv*>(context);
    need(env.calls.release_shot, "release_shot")(env.calls.context, shot);
}

void mark_impact(void* context, oa_ref32, KingdomsShot& shot, int32_t second, int32_t third) {
    sim_mark_weapon_bits(shot, second, third, *static_cast<ShotEnv*>(context));
}

enum class EarlyWait { mind, stone };

void step_special(KingdomsShot& shot, ShotEnv& env, EarlyWait wait, map::ImpactScore score) {
    const KingdomsUnit* owner = unit_from(env.units, shot.owner);
    if (wait == EarlyWait::mind && !owner_keeps_shot(owner))
        need(env.calls.release_shot, "release_shot")(env.calls.context, shot);
    if (env.game == nullptr)
        missing("sim_tick");
    const uint32_t now = env.game->sim_tick;
    if (now < shot.ready_tick) {
        if (wait == EarlyWait::stone && !owner_keeps_shot(owner))
            need(env.calls.release_shot, "release_shot")(env.calls.context, shot);
        return;
    }
    const KingdomsWeapon* weapon = weapon_from(env.weapons, shot.weapon);
    if (weapon == nullptr)
        missing("weapon");
    if (now == shot.ready_tick) {
        if (wait == EarlyWait::stone && !owner_keeps_shot(unit_from(env.units, shot.owner)))
            need(env.calls.release_shot, "release_shot")(env.calls.context, shot);
        start_pictures(shot, *weapon, env);
        return;
    }
    for (uint32_t n = 0;;) {
        const KingdomsWeapon* again = weapon_from(env.weapons, shot.weapon);
        if (again == nullptr)
            missing("weapon");
        if (n >= static_cast<uint32_t>(again->velocity_divisor))
            break;
        if (advance_one(shot, *again, env)) {
            KingdomsUnit* hit = unit_from(env.units, shot.hit_unit);
            const KingdomsUnitDef* def = hit == nullptr ? nullptr : def_of(env, *hit);
            const KingdomsPlayer* seat = shot.owner_byte < OA_KINGDOMS_PLAYER_RECORD_COUNT
                                             ? &env.game->players[shot.owner_byte]
                                             : nullptr;
            map::ImpactHooks hooks{env.effects};
            hooks.context = &env;
            hooks.prepare = prepare_impact;
            hooks.mark = mark_impact;
            map::sim_resolve_area_impact(
                *env.game,
                env.plots,
                shot,
                *again,
                hit,
                def,
                seat,
                static_cast<int32_t>(env.mission_water),
                k_dispatch_mode,
                0,
                score,
                hooks
            );
            return;
        }
        ++n;
    }
    const KingdomsWeapon* after = weapon_from(env.weapons, shot.weapon);
    if (after == nullptr)
        missing("weapon");
    finish_flight(shot, *after, env);
}

int32_t refusal(
    const KingdomsUnit* unit, const KingdomsShot& shot, bool stone, bool freeze, const ShotEnv& env
) noexcept {
    if (unit == nullptr)
        return 0;
    if (unit->seat_byte == shot.owner_byte)
        return 0;
    if (unit->motion == 0)
        return 0;
    const KingdomsUnitDef* def = def_of(env, *unit);
    if (def == nullptr)
        return 0;
    if ((def->capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0)
        return 0;
    if (stone && (def->special_flags & OA_KINGDOMS_SPECIAL_CANT_STONE) != 0)
        return 0;
    if (freeze && (def->special_flags & OA_KINGDOMS_SPECIAL_CANT_FREEZE) != 0)
        return 0;
    if (!(unit->build_remaining <= 0.f))
        return 0;
    return 1;
}

int32_t roll_against(const KingdomsUnit& unit, float scale, ShotEnv& env) {
    int32_t level = need(env.calls.veteran_level, "veteran_level")(env.calls.context, unit);
    int32_t percent =
        static_cast<int32_t>((static_cast<uint32_t>(level) + k_level_bias) * k_level_scale);
    if (percent > k_percent_cap)
        percent = k_percent_cap;
    if (env.random_state == nullptr)
        missing("random_state");
    const int32_t draw = oa::base::rand15::rand15_step(env.random_state);
    const int32_t roll = divide_draw(draw, k_percent_span);
    const int32_t threshold = oa::base::game_math::truncate_low32(
        static_cast<double>(percent) * static_cast<double>(scale)
    );
    return roll < threshold ? 2 : 1;
}

void emit_weapon_picture(const KingdomsShot& shot, KingdomsUnit& unit, ShotEnv& env) {
    const KingdomsWeapon* weapon = weapon_from(env.weapons, shot.weapon);
    if (weapon == nullptr)
        missing("weapon");
    const int32_t position[3] = {unit.pos_x, unit.pos_y, unit.pos_z};
    need(env.calls.emit_at, "emit_at")(
        env.calls.context, position, weapon->explosion_class, weapon->lightmap
    );
}

uint32_t spread_marks(uint32_t marks) noexcept {
    uint32_t low = 0;
    const bool primary = (marks & (1u << k_mark_primary_shift)) != 0;
    if (primary)
        low |= k_out_primary;
    if ((marks & (1u << k_mark_pair_shift)) != 0)
        low |= primary ? k_out_pair_set : k_out_pair_clear;
    if ((marks & (1u << k_mark_bit2_shift)) != 0)
        low |= k_out_bit2;
    if ((marks & (1u << k_mark_bit3_shift)) != 0)
        low |= k_out_bit3;
    if ((marks & (1u << k_mark_bit4_shift)) != 0)
        low |= k_out_bit4;
    if ((marks & (1u << k_mark_bit6_shift)) != 0)
        low |= k_out_bit6;
    return low;
}

} // namespace

KingdomsUnit* unit_from(const UnitWindow& window, oa_ref32 ref) noexcept {
    if (ref == 0 || window.begin == nullptr)
        return nullptr;
    return indexed_unit(window, ref - 1);
}

oa_ref32 ref_of(const UnitWindow& window, const KingdomsUnit* unit) noexcept {
    if (unit == nullptr || window.begin == nullptr || unit < window.begin || unit > window.end)
        return 0;
    return static_cast<oa_ref32>(unit - window.begin) + 1;
}

int32_t sim_order_weapon_wait(
    KingdomsUnit& unit, orders::OrderPiece& piece, uint32_t /*unused*/, ShotEnv& env
) {
    if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) != 0)
        need(env.calls.fire_armed, "fire_armed")(env.calls.context, unit);
    if (env.draw_state == nullptr)
        missing("draw_state");
    const uint32_t draw =
        oa::base::game_math::random_bounded(*env.draw_state, static_cast<uint32_t>(k_arm_bound));
    if (env.game == nullptr)
        missing("sim_tick");
    orders::sim_sleep_piece(piece, draw + k_arm_bias, *env.game);
    return k_arm_result;
}

KingdomsUnit*
sim_mark_weapon_bits(KingdomsShot& shot, int32_t second, int32_t third, ShotEnv& env) {
    KingdomsUnit* owner = unit_from(env.units, shot.owner);
    if (owner == nullptr)
        return nullptr;
    const int32_t doubled = static_cast<int32_t>(static_cast<uint32_t>(third) << 1);
    if (second > doubled) {
        owner->dirty_bits |= k_dirty_wide;
        return owner;
    }
    const uint32_t which = shot.flags & (k_slot_index_mask << k_slot_flag_shift);
    if (which == 0)
        owner->dirty_bits |= k_dirty_slot0;
    else if (which == (1u << k_slot_flag_shift))
        owner->dirty_bits |= k_dirty_slot1;
    else
        owner->dirty_bits |= k_dirty_slot2;
    return owner;
}

void sim_command_bluefire_reload(const EffectLabels& labels, uint8_t& flag) {
    if (labels.count != k_label_count) {
        flag = 0;
        return;
    }
    constexpr const char* words[] = {
        k_word_fire, k_word_joy, k_word_frozen, k_word_blue, k_word_reload
    };
    int32_t index = 1;
    for (const char* expected : words) {
        const char* got = index < labels.count ? labels.entry[index] : k_empty;
        if (std::strcmp(need(got, "command_token"), expected) != 0) {
            flag = 0;
            return;
        }
        ++index;
    }
    flag = 1;
}

int32_t sim_experience_at_least_one(
    const KingdomsUnit& veteran, const KingdomsUnit& target, int32_t count, ShotEnv& env
) {
    const auto strength = need(env.calls.experience_scale, "experience_scale");
    const double scale = strength(veteran, *need(env.walk, "walk"));
    const KingdomsUnitDef* veteran_def = def_of(env, veteran);
    const KingdomsUnitDef* target_def = def_of(env, target);
    if (veteran_def == nullptr || target_def == nullptr)
        missing("unit_def");
    const auto health = static_cast<int32_t>(target_def->max_damage);
    const double worker = static_cast<double>(veteran_def->worker_time);
    const double factor = static_cast<double>(std::bit_cast<float>(k_worker_bits));
    const double product =
        scale * static_cast<double>(health) * worker * static_cast<double>(count) * factor;
    const int32_t truncated = oa::base::game_math::truncate_low32(product);
    if (truncated <= 1)
        return 1;
    return truncated;
}

void cob_emit_piece_burst(
    const SpreadSource& source, oa_ref32 subject, uint32_t marks, ShotEnv& env
) {
    if ((marks & (1u << k_spread_skip_shift)) == 0) {
        if (env.draw_state == nullptr)
            missing("draw_state");
        SpreadBurst burst{};
        burst.source = source.piece;
        burst.subject = subject;
        const uint32_t along = oa::base::game_math::random_bounded(
            *env.draw_state, static_cast<uint32_t>(k_spread_bound)
        );
        const uint32_t across = oa::base::game_math::random_bounded(
            *env.draw_state, static_cast<uint32_t>(k_spread_across_bound)
        );
        const uint32_t vertical = oa::base::game_math::random_bounded(
            *env.draw_state, static_cast<uint32_t>(k_spread_bound)
        );
        burst.along = static_cast<int32_t>(
            static_cast<uint32_t>(k_spread_center - static_cast<int32_t>(along)) << k_spread_shift
        );
        burst.across = static_cast<int32_t>(across << k_spread_across_shift);
        burst.vertical = static_cast<int32_t>(
            static_cast<uint32_t>(k_spread_center - static_cast<int32_t>(vertical))
            << k_spread_shift
        );
        burst.reach = k_spread_reach;
        burst.primary = (marks & (1u << k_mark_primary_shift)) != 0 ? 1 : 0;
        burst.marks = spread_marks(marks);
        need(env.calls.emit_burst, "emit_burst")(env.calls.context, burst);
    }
    if ((marks & k_spread_picture_gate) == 0)
        return;
    int32_t out[3] = {};
    int32_t* filled = need(env.calls.spread_position, "spread_position")(
        env.calls.context, out, source.piece, subject
    );
    if (filled == nullptr)
        missing("spread_position");
    const int32_t position[3] = {filled[0], filled[1], filled[2]};
    auto emit = [&](int32_t kind, int32_t extra) {
        need(env.calls.emit_at, "emit_at")(env.calls.context, position, kind, extra);
    };
    if ((marks & (1u << k_pic_shift_0)) != 0)
        emit(k_pic_kind_0, k_pic_extra_0);
    if ((marks & (1u << k_pic_shift_1)) != 0)
        emit(k_pic_kind_1, k_pic_extra_1);
    if ((marks & (1u << k_pic_shift_2)) != 0)
        emit(k_pic_kind_2, k_pic_extra_2);
    if ((marks & (1u << k_pic_shift_3)) != 0)
        emit(k_pic_kind_3, k_pic_extra_3);
    if ((marks & (1u << k_pic_shift_4)) != 0 && env.spread_extra != 0)
        emit(k_pic_kind_4, k_pic_extra_rest);
    if ((marks & (1u << k_pic_shift_5)) != 0)
        emit(k_pic_kind_5, k_pic_extra_rest);
    if ((marks & (1u << k_pic_shift_6)) != 0)
        emit(k_pic_kind_6, k_pic_extra_rest);
    if ((marks & (1u << k_pic_shift_7)) != 0)
        emit(k_pic_kind_7, k_pic_extra_rest);
    if ((marks & (1u << k_pic_shift_8)) != 0)
        emit(k_pic_kind_8, k_pic_extra_rest);
}

KingdomsShot* sim_claim_shot(ShotPool& pool) {
    if (pool.count >= k_shot_limit || pool.count < 0)
        return nullptr;
    KingdomsShot& shot = pool.shots[static_cast<std::size_t>(pool.count)];
    ++pool.count;
    shot.target = 0;
    shot.flags &= ~OA_KINGDOMS_SHOT_DEAD;
    shot.effect = 0;
    shot.object_a = 0;
    shot.object_b = 0;
    shot.object_c = 0;
    shot.model = 0;
    return &shot;
}

int32_t
sim_scatter_weapon_damage(KingdomsShot& shot, KingdomsUnit& unit, float scale, ShotEnv& env) {
    if (env.damage_scatter == 0)
        return 0;
    const KingdomsWeapon* weapon = weapon_from(env.weapons, shot.weapon);
    if (weapon == nullptr)
        missing("weapon_damage");
    const int32_t base =
        need(env.calls.weapon_damage, "weapon_damage")(env.calls.context, *weapon, unit);
    double wide = static_cast<double>(base) * static_cast<double>(scale);
    KingdomsUnit* owner = unit_from(env.units, shot.owner);
    if (owner_keeps_shot(owner))
        wide *= static_cast<double>(owner->attack_work);
    const float armor = unit.armor_work;
    if (armor > 0.f)
        wide *= 1.0 / static_cast<double>(armor);
    float stored = static_cast<float>(wide);
    const double band = static_cast<double>(stored) * std::bit_cast<double>(k_fifteen_bits);
    const int32_t span = oa::base::game_math::truncate_low32(band);
    if (env.random_state == nullptr)
        missing("random_state");
    const int32_t draw = oa::base::rand15::rand15_step(env.random_state);
    const int32_t jitter = wrapped_diff(divide_draw(draw, wrapped_sum(span, span)), span);
    stored = static_cast<float>(static_cast<double>(stored) + static_cast<double>(jitter));
    if (env.damage_scale == nullptr)
        missing("damage_scale");
    if (env.damage_scale->doubled != 0)
        stored = static_cast<float>(static_cast<double>(stored) + static_cast<double>(stored));
    if (env.damage_scale->halved != 0)
        stored =
            static_cast<float>(static_cast<double>(stored) * std::bit_cast<double>(k_half_bits));
    const uint16_t facing = oa::base::game_math::direction(
        wrapped_diff(shot.live_x, unit.pos_x), wrapped_diff(shot.live_z, unit.pos_z)
    );
    const auto heading = static_cast<int32_t>(static_cast<uint16_t>(facing - unit.heading));
    const int32_t damage = oa::base::game_math::truncate_low32(static_cast<double>(stored));
    const int32_t kind = static_cast<int32_t>(weapon->flags & OA_KINGDOMS_WEAPON_DAMAGE_MASK);
    need(env.calls.submit_hit, "submit_hit")(env.calls.context, owner, unit, damage, kind, heading);
    return damage;
}

int32_t sim_probe_shot_cell(KingdomsShot& shot, ShotEnv& env) {
    if (env.pool == nullptr)
        missing("shot_pool");
    if (env.game == nullptr)
        missing("game");
    if (env.features == nullptr)
        missing("features");
    const sim::map::CellPoint point{shot.live_x, shot.live_y, shot.live_z};
    const int32_t live[] = {point.x, point.y, point.z};
    const sim::map::MapPlot* plot =
        env.plots.empty() ? need(env.calls.plot_at, "plot_at")(env.calls.context, live)
                          : sim::map::map_plot_cell_at_world(*env.game, env.plots, point);
    if (plot == nullptr)
        return 1;
    shot.hit_unit = 0;
    KingdomsShot* slide = shot_from(*env.pool, shot.slide_link);
    if (slide != nullptr) {
        const int32_t dx = wrapped_diff(shot.live_x, slide->live_x);
        const int32_t dy = wrapped_diff(shot.live_y, slide->live_y);
        const int32_t dz = wrapped_diff(shot.live_z, slide->live_z);
        const KingdomsWeapon* weapon = weapon_from(env.weapons, shot.weapon);
        if (weapon == nullptr)
            missing("weapon");
        const auto area = static_cast<uint32_t>(weapon->area_of_effect);
        const auto area_sq = static_cast<int32_t>(area * area);
        const int32_t high = oa::base::game_math::squared_magnitude_high(dy, dx, dz);
        if (high < area_sq)
            return 2;
    }
    const int32_t average =
        (static_cast<int32_t>(plot->high_height) + static_cast<int32_t>(plot->low_height)) / 2;
    shot.sample_height = static_cast<int16_t>(average);
    const KingdomsWeapon* weapon = weapon_from(env.weapons, shot.weapon);
    if (weapon == nullptr)
        missing("weapon");
    if (plot->ground_unit != 0) {
        KingdomsUnit* ground = indexed_unit(env.units, plot->ground_unit);
        if (alive_in_window(env.units, ground) && ground->seat_byte != shot.owner_byte) {
            const uint8_t hits = static_cast<uint8_t>(
                need(env.calls.hits_unit, "hits_unit")(env.calls.context, weapon->behavior)
            );
            int32_t blocked{};
            if (hits == 0)
                blocked = need(env.calls.point_inside_unit, "point_inside_unit")(
                    env.calls.context, *ground, live
                );
            if (hits != 0 || blocked != 0) {
                shot.hit_unit = ref_of(env.units, ground);
                return 2;
            }
        }
    }
    if (plot->air_unit != 0 && plot->air_unit != sim::map::feature_none) {
        KingdomsUnit* air = indexed_unit(env.units, plot->air_unit);
        if (alive_in_window(env.units, air) && air->seat_byte != shot.owner_byte) {
            const KingdomsUnitDef* def = def_of(env, *air);
            if (def == nullptr)
                missing("unit_def");
            const int32_t bottom = wrapped_sum(def->extent_min_y, air->pos_y);
            const int32_t top = wrapped_sum(def->extent_or_model, air->pos_y);
            if (shot.live_y >= bottom && shot.live_y <= top) {
                shot.hit_unit = ref_of(env.units, air);
                return 2;
            }
        }
    }
    if ((weapon->flags & OA_KINGDOMS_WEAPON_UNITS_ONLY) != 0)
        return 0;
    const auto height = static_cast<int32_t>(static_cast<int16_t>(shot.live_y >> 16));
    const uint16_t word = plot->feature;
    const KingdomsFeature* feature = nullptr;
    if (word < sim::map::feature_index_limit) {
        if (static_cast<int32_t>(word) < env.game->feature_def_count)
            feature = &env.features[word];
    } else if (word == sim::map::feature_continuation) {
        const uint16_t anchor = sim::map::feature_index(*env.game, *plot);
        if (anchor < sim::map::feature_index_limit)
            feature = &env.features[anchor];
    }
    if (feature != nullptr) {
        const int32_t limit =
            static_cast<int32_t>(feature->height) + static_cast<int32_t>(plot->low_height);
        if (height <= limit)
            return 2;
    }
    if (height <= static_cast<int32_t>(plot->low_height)) {
        if ((weapon->flags & OA_KINGDOMS_WEAPON_GROUND_BOUNCE) != 0) {
            int32_t step = shot.step_y;
            if (step < 0)
                step += k_bounce_bias;
            shot.step_y = -(step >> k_bounce_shift);
        } else {
            return 2;
        }
        return 0;
    }
    if ((weapon->flags & OA_KINGDOMS_WEAPON_WATER) != 0)
        return 0;
    if (height >= static_cast<int32_t>(env.game->sea_level))
        return 0;
    if (env.mission_water != 0)
        return 0;
    return 2;
}

void render_release_focus_object(KingdomsShot& shot, ShotEnv& env) {
    auto& game = *need(env.game, "game");
    const bool followed =
        env.focus != nullptr
            ? *env.focus == &shot
            : game.focus_object != 0 &&
                  shot_from(*need(env.pool, "shot_pool"), game.focus_object) == &shot;
    if (followed) {
        game.hold_x = static_cast<uint32_t>(shot.live_x);
        game.hold_y = shot.live_y;
        game.hold_z = static_cast<uint32_t>(shot.live_z);
        const auto& weapon = *need(weapon_from(env.weapons, shot.weapon), "shot weapon");
        game.view_hold = static_cast<int16_t>(weapon.hold_time);
        game.focus_object = 0;
        if (env.focus != nullptr)
            *env.focus = nullptr;
    }

    const auto& calls = env.calls;
    const auto release = [&calls](oa_ref32 object) {
        constexpr int32_t delete_flag = 1;
        if (object != 0)
            need(calls.release_attachment, "release_attachment")(
                calls.context, object, delete_flag
            );
    };
    release(shot.object_a);
    shot.object_a = 0;
    if (shot.effect != 0)
        need(calls.destroy_effect, "render_destroy_effect")(calls.context, shot.effect);
    shot.effect = 0;
    release(shot.object_b);
    shot.object_b = 0;
    release(shot.object_c);
    shot.object_c = 0;
    shot.flags |= OA_KINGDOMS_SHOT_DEAD;
}

void sim_compact_shots(ShotEnv& env) {
    if (env.pool == nullptr)
        missing("shot_pool");
    ShotPool& pool = *env.pool;
    if (pool.count <= k_empty_count)
        return;
    const int32_t original = pool.count;
    int32_t kept = original;
    KingdomsShot* dest = nullptr;

    struct LinkFix {
        uint16_t dest_index;
        uint16_t target_index;
    };

    LinkFix fixes[k_shot_limit];
    int32_t fix_count = 0;
    for (int32_t index = 0; index < original; ++index) {
        KingdomsShot& shot = pool.shots[static_cast<std::size_t>(index)];
        shot.link_index = static_cast<uint16_t>(index);
        if ((shot.flags & OA_KINGDOMS_SHOT_DEAD) != 0) {
            if (dest == nullptr)
                dest = &shot;
            --kept;
            continue;
        }
        if (dest == nullptr)
            continue;
        if (env.focus != nullptr && *env.focus == &shot)
            *env.focus = dest;
        if (shot.slide_link != 0 && fix_count < k_shot_limit) {
            fixes[fix_count].dest_index = static_cast<uint16_t>(dest - pool.shots);
            fixes[fix_count].target_index = static_cast<uint16_t>(shot.slide_link - 1);
            ++fix_count;
        }
        *dest = shot;
        ++dest;
    }
    pool.count = kept;
    if (fix_count == 0)
        return;
    int32_t repaired = 0;
    for (int32_t index = 0; index < kept; ++index) {
        KingdomsShot& shot = pool.shots[static_cast<std::size_t>(index)];
        for (int32_t fix = 0; fix < fix_count; ++fix) {
            if (shot.link_index != fixes[fix].target_index)
                continue;
            pool.shots[fixes[fix].dest_index].slide_link = shot_ref(pool, &shot);
            ++repaired;
            if (repaired == fix_count)
                return;
        }
    }
}

void sim_alloc_weapon_array(ShotPool& pool) {
    for (int32_t index = 0; index < k_shot_limit; ++index)
        pool.shots[index] = KingdomsShot{};
    pool.count = 0;
}

void sim_init_weapon_slots(KingdomsUnit& unit, ShotEnv& env) {
    int32_t longest = 0;
    for (int32_t index = 0; index < k_slot_count; ++index) {
        KingdomsWeaponSlot& slot = unit.weapons[index];
        const auto flags = static_cast<uint16_t>(slot.flags);
        uint16_t next = static_cast<uint16_t>(
            (flags & k_slot_keep_mask) | static_cast<uint16_t>(index & k_slot_index_mask)
        );
        slot.switch_reload = 0;
        slot.flags = next;
        next = static_cast<uint16_t>((next & k_slot_high_keep) | OA_KINGDOMS_SLOT_ATTACHED);
        slot.flags = next;
        // A received spawn may name definition zero during attachment.
        if (env.definitions.items == nullptr ||
            static_cast<int64_t>(unit.def) >= env.definitions.count)
            missing("unit_def");
        const KingdomsUnitDef* def = &env.definitions.items[unit.def];
        slot.weapon = slot_reference(*def, static_cast<uint32_t>(index));
        const KingdomsWeapon* weapon = weapon_from(env.weapons, slot.weapon);
        if (weapon == nullptr)
            continue;
        if (static_cast<int32_t>(weapon->reload_time) > longest)
            longest = weapon->reload_time;
    }
    const int32_t ticks = (longest * k_reload_thousand) / k_reload_divisor;
    need(env.calls.run_script, "run_script")(
        env.calls.context, unit.script, k_max_reload, 0, 0, 1, ticks, 0, 0, 0
    );
}

void sim_step_convert_shot(KingdomsShot& shot, ShotEnv& env) {
    step_special(shot, env, EarlyWait::mind, score_impact<sim_roll_convert_target>);
}

int32_t sim_roll_convert_target(KingdomsShot& shot, KingdomsUnit* unit, float scale, ShotEnv& env) {
    if (refusal(unit, shot, false, false, env) == 0)
        return 0;
    if (unit->carrier != 0)
        return 0;
    const KingdomsUnitDef* def = def_of(env, *unit);
    if (def != nullptr && (def->capability_flags & OA_KINGDOMS_CAP_CANT_CAPTURE) != 0)
        return 0;
    const int32_t rolled = roll_against(*unit, scale, env);
    if (rolled != 2)
        return rolled;
    if (env.game == nullptr)
        missing("players");
    if (shot.owner_byte >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        missing("players");
    need(env.calls.take_mind, "take_mind")(
        env.calls.context, *unit, env.game->players[shot.owner_byte], 0
    );
    emit_weapon_picture(shot, *unit, env);
    return 2;
}

void sim_step_kind14_shot(KingdomsShot& shot, ShotEnv& env) {
    step_special(shot, env, EarlyWait::stone, score_impact<sim_roll_kind14_damage>);
}

int32_t sim_roll_kind14_damage(KingdomsShot& shot, KingdomsUnit* unit, float scale, ShotEnv& env) {
    if (refusal(unit, shot, true, false, env) == 0)
        return 0;
    const int32_t rolled = roll_against(*unit, scale, env);
    if (rolled != 2)
        return rolled;
    KingdomsUnit* owner = unit_from(env.units, shot.owner);
    need(env.calls.submit_hit, "submit_hit")(env.calls.context, owner, *unit, 1, k_stone_kind, 0);
    emit_weapon_picture(shot, *unit, env);
    return 2;
}

void sim_step_kind15_shot(KingdomsShot& shot, ShotEnv& env) {
    step_special(shot, env, EarlyWait::stone, score_impact<sim_roll_kind15_damage>);
}

int32_t sim_roll_kind15_damage(KingdomsShot& shot, KingdomsUnit* unit, float scale, ShotEnv& env) {
    if (refusal(unit, shot, false, true, env) == 0)
        return 0;
    const int32_t rolled = roll_against(*unit, scale, env);
    if (rolled != 2)
        return rolled;
    KingdomsUnit* owner = unit_from(env.units, shot.owner);
    need(env.calls.submit_hit, "submit_hit")(env.calls.context, owner, *unit, 1, k_freeze_kind, 0);
    emit_weapon_picture(shot, *unit, env);
    return 2;
}

void sim_switch_weapon(KingdomsUnit& unit, uint32_t choice, const ShotEnv& env) {
    constexpr uint32_t selection_shift = 30;
    constexpr uint32_t changed_slot = 0x40;
    const auto* def = def_of(env, unit);
    if (!def)
        missing("unit_def");
    const uint32_t previous = unit.flags >> selection_shift;
    if (!(def->trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) || previous >= k_slot_count ||
        choice == previous || choice >= k_slot_count || !unit.weapons[choice].weapon)
        return;
    sim_clear_weapon_target(env, unit, previous);
    unit.flags = (unit.flags & ~OA_KINGDOMS_UNIT_WEAPON_SELECT) | (choice << selection_shift);
    unit.dirty_bits |= changed_slot;
    const auto* weapon = weapon_from(env.weapons, slot_reference(*def, choice));
    if (!weapon)
        missing("weapon");
    unit.weapons[choice].switch_reload = weapon->switch_reload_time;
    need(env.calls.run_script, "run_script")(
        env.calls.context,
        unit.script,
        "SwitchWeapon",
        0,
        0,
        1,
        static_cast<int32_t>(choice),
        0,
        0,
        0
    );
}

void sim_start_fire_weapon(KingdomsUnit& unit, KingdomsWeaponSlot& slot, ShotEnv& env) {
    const KingdomsWeapon* weapon = weapon_from(env.weapons, slot.weapon);
    if (weapon == nullptr)
        missing("weapon");
    const int32_t reload = weapon->reload_time;
    const double scaled_wide = static_cast<double>(reload) * std::bit_cast<double>(k_fifth_bits);
    const int32_t scaled = oa::base::game_math::truncate_low32(scaled_wide);
    if (env.random_state == nullptr)
        missing("random_state");
    const int32_t draw = oa::base::rand15::rand15_step(env.random_state);
    const int32_t span = wrapped_sum(scaled, scaled);
    const int32_t quotient = divide_draw(draw, span);
    slot.switch_reload = static_cast<uint16_t>(
        static_cast<uint16_t>(reload) + static_cast<uint16_t>(quotient - scaled)
    );
    uint32_t bit = k_dirty_other;
    if ((weapon->flags & OA_KINGDOMS_WEAPON_COMMAND_FIRE) != 0) {
        bit = k_dirty_command;
    } else {
        const KingdomsUnitDef* def = def_of(env, unit);
        if (def == nullptr)
            missing("unit_def");
        const bool has_weapons = (def->trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0;
        const uint32_t selected = unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT;
        if (has_weapons && selected < OA_KINGDOMS_UNIT_WEAPON_SELECT)
            bit = k_dirty_primary;
        else if ((slot.flags & k_slot_index_mask) == 0)
            bit = k_dirty_primary;
    }
    unit.dirty_bits |= bit;
    const int32_t slot_index = static_cast<int32_t>(slot.flags & k_slot_index_mask);
    need(env.calls.run_script, "run_script")(
        env.calls.context, unit.script, k_fire_weapon, 0, 0, 1, slot_index, 0, 0, 0
    );
    need(env.calls.after_fire, "after_fire")(env.calls.context, unit, slot_index);
}

KingdomsShot* sim_spawn_shot(
    oa_ref32 behavior, KingdomsUnit& unit, const ProjectileNotice& notice, ShotEnv& env
) {
    if (env.pool == nullptr)
        missing("shot_pool");
    KingdomsWeaponSlot& slot = unit.weapons[notice.weapon_index];
    KingdomsShot* shot = sim_claim_shot(*env.pool);
    if (shot == nullptr)
        return nullptr;
    shot->weapon = slot.weapon;
    if (env.game == nullptr)
        missing("sim_tick");
    shot->owner = ref_of(env.units, &unit);
    shot->tick = env.game->sim_tick;
    shot->owner_byte = unit.seat_byte;
    const KingdomsWeapon* weapon = weapon_from(env.weapons, slot.weapon);
    if (weapon == nullptr)
        missing("weapon");
    shot->burst_left = weapon->burst;
    const uint32_t slot_bits = (slot.flags & k_slot_index_mask) << k_slot_flag_shift;
    shot->flags = slot_bits | (shot->flags & ~(k_slot_index_mask << k_slot_flag_shift));
    KingdomsUnit* target = nullptr;
    if (notice.target != 0)
        target = indexed_unit(env.units, notice.target);
    if (!alive_in_window(env.units, target))
        target = nullptr;
    shot->target = ref_of(env.units, target);
    slot.aim_a = static_cast<uint16_t>(static_cast<uint16_t>(notice.aim_a) << 8);
    slot.aim_b = static_cast<uint16_t>(static_cast<uint16_t>(notice.aim_b) << 8);
    shot->pos_a = static_cast<int32_t>(notice.x) << 16;
    shot->pos_b = static_cast<int32_t>(notice.y) << 16;
    shot->pos_c = static_cast<int32_t>(notice.z) << 16;
    need(env.calls.on_spawn, "on_spawn")(env.calls.context, behavior, *shot, unit, slot);
    return shot;
}

int32_t sim_point_in_weapon_range(
    const KingdomsUnit& unit, const int32_t point[3], const KingdomsWeapon& weapon
) noexcept {
    if (weapon.range == 0)
        return 1;
    const int32_t dx = wrapped_diff(point[0], unit.pos_x);
    const int32_t dz = wrapped_diff(point[2], unit.pos_z);
    const int32_t high = oa::base::game_math::squared_magnitude_high(dz, dx, 0);
    const auto range = static_cast<uint32_t>(weapon.range);
    const auto limit = static_cast<int32_t>(range * range);
    return high <= limit ? 1 : 0;
}

int32_t sim_target_in_weapon_range(
    const KingdomsUnit& firer, const KingdomsUnit& target, const KingdomsWeapon& weapon
) noexcept {
    const uint32_t occupy = target.flags & k_occupy_mask;
    if ((weapon.flags & OA_KINGDOMS_WEAPON_TO_AIR) != 0 && occupy != k_occupy_air)
        return 0;
    if ((weapon.flags & OA_KINGDOMS_WEAPON_NO_AIR) != 0 && occupy == k_occupy_air)
        return 0;
    const int32_t point[3] = {target.pos_x, target.pos_y, target.pos_z};
    return sim_point_in_weapon_range(firer, point, weapon);
}

void sim_pulse_weapon_effect(KingdomsShot& shot, ShotEnv& env) {
    const KingdomsWeapon* weapon = weapon_from(env.weapons, shot.weapon);
    if (weapon == nullptr)
        missing("weapon");
    if ((weapon->flags & OA_KINGDOMS_WEAPON_SMOKE_TRAIL) == 0)
        return;
    if (env.game == nullptr)
        missing("sim_tick");
    if (env.game->sim_tick < static_cast<uint32_t>(shot.smoke_due))
        return;
    int32_t live[] = {shot.live_x, shot.live_y, shot.live_z};
    need(env.calls.emit_smoke, "emit_smoke")(env.calls.context, live, 0);
    shot.smoke_due = static_cast<int32_t>(
        static_cast<uint32_t>(shot.smoke_due) + static_cast<uint32_t>(weapon->smoke_delay)
    );
}

int32_t sim_forward_point_range(
    const KingdomsUnit& unit, const int32_t point[3], const KingdomsWeapon& weapon
) noexcept {
    return sim_point_in_weapon_range(unit, point, weapon);
}

int32_t sim_forward_target_range(
    const KingdomsUnit& firer, const KingdomsUnit& target, const KingdomsWeapon& weapon
) noexcept {
    return sim_target_in_weapon_range(firer, target, weapon);
}

void net_handle_projectile(uint32_t /*unused*/, const ProjectileNotice& notice, ShotEnv& env) {
    if (notice.shooter == 0)
        return;
    KingdomsUnit* unit = indexed_unit(env.units, notice.shooter);
    if (!alive_in_window(env.units, unit))
        return;
    if (notice.weapon_index >= k_slot_count)
        return;
    const KingdomsUnitDef* def = def_of(env, *unit);
    if (def == nullptr)
        return;
    const oa_ref32 weapon_ref = slot_reference(*def, notice.weapon_index);
    if (weapon_ref == 0)
        return;
    const KingdomsWeapon* weapon = weapon_from(env.weapons, weapon_ref);
    if (weapon == nullptr)
        missing("weapon");
    sim_spawn_shot(weapon->behavior, *unit, notice, env);
}

} // namespace oa::kingdoms::sim::combat
