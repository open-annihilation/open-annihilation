// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Claiming shots, firing them, and stepping mind, stone and freeze shots.

#include "oa/kingdoms/sim/combat.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/base/rand15.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/sim/projectiles_shared/map_edge.hpp"
#include "oa/sim/projectiles_shared/shot_cell.hpp"
#include "oa/sim/projectiles_shared/shot_pool.hpp"
#include "shot_records.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::kingdoms::sim::combat {
using oa::base::game_math::wrap_add;
using oa::base::game_math::wrap_sub;

namespace {

namespace shared = oa::sim::projectiles_shared;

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
constexpr uint32_t k_slot_index_mask = 3u;
constexpr uint32_t k_slot_flag_shift = 2;
constexpr uint32_t k_slot_keep_mask = 0xfffcu;
constexpr uint32_t k_slot_high_keep = 0xff07u;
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
    if (ref == 0 || ref > static_cast<oa_ref32>(pool.limit()))
        return nullptr;
    return &pool.shots[ref - 1];
}

/// The pool with the camera and the pictures that a shot's end reaches.
struct EndingShots : ShotRecords {
    ShotEnv& env;

    [[nodiscard]] bool followed(const KingdomsShot& shot) const {
        const auto& game = *need(env.game, "game");
        if (env.focus != nullptr)
            return *env.focus == &shot;
        return game.focus_object != 0 &&
               shot_from(*need(pool, "shot_pool"), game.focus_object) == &shot;
    }

    void hold(const KingdomsShot& shot) const {
        auto& game = *env.game;
        game.hold_x = static_cast<uint32_t>(shot.live_x);
        game.hold_y = shot.live_y;
        game.hold_z = static_cast<uint32_t>(shot.live_z);
        const auto& weapon = *need(weapon_from(env.weapons, shot.weapon), "shot weapon");
        game.view_hold = static_cast<int16_t>(weapon.hold_time);
        game.focus_object = 0;
        if (env.focus != nullptr)
            *env.focus = nullptr;
    }

    /// Ends the pictures and the effect, in the order the game does.
    void release(KingdomsShot& shot) const {
        const auto& calls = env.calls;
        const auto end = [&calls](oa_ref32 object) {
            constexpr int32_t delete_flag = 1;
            if (object != 0)
                need(calls.release_attachment, "release_attachment")(
                    calls.context, object, delete_flag
                );
        };
        end(shot.object_a);
        shot.object_a = 0;
        if (shot.effect != 0)
            need(calls.destroy_effect, "render_destroy_effect")(calls.context, shot.effect);
        shot.effect = 0;
        end(shot.object_b);
        shot.object_b = 0;
        end(shot.object_c);
        shot.object_c = 0;
    }

    void follow(int32_t from, int32_t to) const {
        if (env.focus != nullptr && *env.focus == &at(from))
            *env.focus = &at(to);
    }
};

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
    shot.live_x = wrap_add(shot.live_x, shot.step_component_a);
    shot.live_y = wrap_add(shot.live_y, shot.step_y);
    shot.live_z = wrap_add(shot.live_z, shot.step_component_b);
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
    ShotRecords records{&pool};
    return shared::claim(records);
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
    const int32_t jitter = wrap_sub(divide_draw(draw, wrap_add(span, span)), span);
    stored = static_cast<float>(static_cast<double>(stored) + static_cast<double>(jitter));
    if (env.damage_scale == nullptr)
        missing("damage_scale");
    if (env.damage_scale->doubled != 0)
        stored = static_cast<float>(static_cast<double>(stored) + static_cast<double>(stored));
    if (env.damage_scale->halved != 0)
        stored =
            static_cast<float>(static_cast<double>(stored) * std::bit_cast<double>(k_half_bits));
    const uint16_t facing = oa::base::game_math::direction(
        wrap_sub(shot.live_x, unit.pos_x), wrap_sub(shot.live_z, unit.pos_z)
    );
    const auto heading = static_cast<int32_t>(static_cast<uint16_t>(facing - unit.heading));
    const int32_t damage = oa::base::game_math::truncate_low32(static_cast<double>(stored));
    const int32_t kind = static_cast<int32_t>(weapon->flags & OA_KINGDOMS_WEAPON_DAMAGE_MASK);
    need(env.calls.submit_hit, "submit_hit")(env.calls.context, owner, unit, damage, kind, heading);
    return damage;
}

namespace {

struct ShotCellAccess {
    KingdomsShot& shot;
    ShotEnv& env;
    const int32_t* live{};
    const KingdomsWeapon* weapon{};

    /// Clears the previous hit only after a plot is found.
    void clear_hit() { shot.hit_unit = 0; }

    /// Saves the unit for the impact step.
    void hit(uint16_t slot) { shot.hit_unit = ref_of(env.units, indexed_unit(env.units, slot)); }

    /// Reads the moved shot's position.
    shared::Vector position() const { return {shot.live_x, shot.live_y, shot.live_z}; }

    /// Resolves the linked shot in the pool.
    std::optional<shared::Vector> linked_position() const {
        if (const auto* slide = shot_from(*env.pool, shot.slide_link))
            return shared::Vector{slide->live_x, slide->live_y, slide->live_z};
        return std::nullopt;
    }

    /// Reads the linked shot test's radius.
    uint32_t radius() const {
        return need(weapon_from(env.weapons, shot.weapon), "weapon")->area_of_effect;
    }

    /// Stores the sample before checking the weapon for map contacts.
    void sample(int16_t average) {
        shot.sample_height = average;
        weapon = need(weapon_from(env.weapons, shot.weapon), "weapon");
    }

    /// Finds a living occupant belonging to another player.
    KingdomsUnit* enemy(uint16_t slot) const {
        auto* unit = indexed_unit(env.units, slot);
        return alive_in_window(env.units, unit) && unit->seat_byte != shot.owner_byte ? unit
                                                                                      : nullptr;
    }

    /// Lets the weapon accept the unit before trying the point test.
    bool hits_ground_unit(uint16_t slot) const {
        auto* ground = enemy(slot);
        if (ground == nullptr)
            return false;
        const auto hits = static_cast<uint8_t>(
            need(env.calls.hits_unit, "hits_unit")(env.calls.context, weapon->behavior)
        );
        return hits != 0 || need(env.calls.point_inside_unit, "point_inside_unit")(
                                env.calls.context, *ground, live
                            ) != 0;
    }

    /// Resolves the air unit's vertical extent.
    std::optional<shared::AirBand> air_band(uint16_t slot) const {
        if (slot == sim::map::feature_none)
            return std::nullopt;
        const auto* air = enemy(slot);
        if (!air)
            return std::nullopt;
        const auto* def = need(def_of(env, *air), "unit_def");
        return shared::AirBand{
            wrap_add(def->extent_min_y, air->pos_y), wrap_add(def->extent_or_model, air->pos_y)
        };
    }

    /// Checks the count for a direct feature and only the reserved range for an anchor.
    std::optional<int32_t> feature_height(const sim::map::MapPlot& plot) const {
        const uint16_t word = plot.feature;
        if (word < sim::map::feature_index_limit) {
            if (static_cast<int32_t>(word) < env.game->feature_def_count)
                return static_cast<int32_t>(env.features[word].height);
        } else if (word == sim::map::feature_continuation) {
            const uint16_t anchor = sim::map::feature_index(*env.game, plot);
            if (anchor < sim::map::feature_index_limit)
                return static_cast<int32_t>(env.features[anchor].height);
        }
        return std::nullopt;
    }

    /// Counts every feature contact, including the same cell twice.
    bool enter_feature() const { return true; }

    /// Tests whether terrain is ignored.
    bool units_only() const { return (weapon->flags & OA_KINGDOMS_WEAPON_UNITS_ONLY) != 0; }

    /// Tests whether ground contact reflects the shot.
    bool bounces() const { return (weapon->flags & OA_KINGDOMS_WEAPON_GROUND_BOUNCE) != 0; }

    /// Reads the vertical step.
    int32_t vertical_speed() const { return shot.step_y; }

    /// Stores the reflected step.
    void reflect(int32_t speed) { shot.step_y = speed; }

    /// Tests whether the weapon travels underwater.
    bool water_weapon() const { return (weapon->flags & OA_KINGDOMS_WEAPON_WATER) != 0; }

    /// Reads the water surface.
    int32_t sea_level() const { return env.game->sea_level; }

    /// Tests the mission's water override.
    bool ignore_water() const { return env.mission_water != 0; }
};

/// How many map cells past the edge air.off-map-targets reaches; 0 without it.
int32_t off_map_margin(const ShotEnv& env) noexcept {
    return env.rules != nullptr ? env.rules->air.off_map_targets.margin_cells : 0;
}

/// Tests a shot against the aircraft past the map's edge.
///
/// Beyond the edge nothing else ends a shot, so it flies on only within the
/// margin, above height zero, toward another player's aircraft, and while the
/// pool is not nearly full.
///
/// @param result what the cell under the shot answered
/// @return that answer, or what an aircraft past the edge makes of it
int32_t probe_off_map_aircraft(KingdomsShot& shot, ShotEnv& env, int32_t result) {
    constexpr int32_t flies_on = 0;
    constexpr int32_t off_the_map = 1;
    constexpr int32_t stopped = 2;
    constexpr int32_t cell_shift = 20;
    const int32_t margin = off_map_margin(env);
    if (margin <= 0 || result == stopped)
        return result;
    const int32_t cell_x = shot.live_x >> cell_shift;
    const int32_t cell_z = shot.live_z >> cell_shift;
    if (result == off_the_map) {
        const bool crowded = env.pool->count >= env.pool->limit() - env.pool->limit() / 10;
        const int32_t past = shared::cells_past_edge(
            cell_x, cell_z, 1, 1, env.game->map_tiles_x, env.game->map_tiles_y
        );
        if (crowded || past > margin || shot.live_y < 0)
            return result;
    }
    bool in_reach = false;
    for (KingdomsUnit* unit : aircraft_in_flight(env)) {
        if (!alive_in_window(env.units, unit) || unit->seat_byte == shot.owner_byte ||
            !within_off_map_margin(env, *unit))
            continue;
        in_reach = true;
        const auto& def = *need(def_of(env, *unit), "unit_def");
        if (cell_x >= unit->cell[0] && cell_x < unit->cell[0] + unit->footprint_x &&
            cell_z >= unit->cell[1] && cell_z < unit->cell[1] + unit->footprint_z &&
            shot.live_y >= wrap_add(def.extent_min_y, unit->pos_y) &&
            shot.live_y <= wrap_add(def.extent_or_model, unit->pos_y)) {
            shot.hit_unit = ref_of(env.units, unit);
            return stopped;
        }
    }
    return in_reach ? flies_on : result;
}

} // namespace

std::span<KingdomsUnit* const> aircraft_in_flight(ShotEnv& env) {
    auto& list = *need(env.aircraft, "aircraft list");
    const uint32_t tick = need(env.game, "game")->sim_tick;
    if (list.listed && list.tick == tick)
        return list.units.first(list.count);
    constexpr uint32_t layer = 3;
    constexpr uint32_t in_the_air = 2;
    list.count = 0;
    list.listed = true;
    list.tick = tick;
    if (env.units.begin == nullptr || env.units.end < env.units.begin)
        return {};
    for (KingdomsUnit* unit = env.units.begin; unit <= env.units.end; ++unit) {
        if (list.count == list.units.size())
            break;
        if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (unit->flags & layer) == in_the_air)
            list.units[list.count++] = unit;
    }
    return list.units.first(list.count);
}

bool within_off_map_margin(const ShotEnv& env, const KingdomsUnit& unit) noexcept {
    const auto& game = *env.game;
    // The map's cells hold an aircraft only when its footprint ends before the last row and column.
    const bool on_cells = unit.cell[0] >= 0 && unit.cell[1] >= 0 &&
                          unit.cell[0] + unit.footprint_x < game.map_tiles_x &&
                          unit.cell[1] + unit.footprint_z < game.map_tiles_y;
    return !on_cells && shared::cells_past_edge(
                            unit.cell[0],
                            unit.cell[1],
                            unit.footprint_x,
                            unit.footprint_z,
                            game.map_tiles_x,
                            game.map_tiles_y
                        ) <= off_map_margin(env);
}

namespace {

/// Tests a shot against the linked shot, the cell and the ground.
int32_t probe_cell_below(KingdomsShot& shot, ShotEnv& env) {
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
    ShotCellAccess access{shot, env, live};
    constexpr shared::CellRules rules{
        .include_surface = true, .stop_at_intercept = true, .truncate_bounce = true
    };
    bool intercepted{};
    const auto kind = shared::probe_cell(access, plot, rules, intercepted);
    if (kind == shared::ContactKind::off_map)
        return 1;
    if (intercepted)
        return 2;
    return kind == shared::ContactKind::none || kind == shared::ContactKind::bounce ? 0 : 2;
}

} // namespace

int32_t sim_probe_shot_cell(KingdomsShot& shot, ShotEnv& env) {
    return probe_off_map_aircraft(shot, env, probe_cell_below(shot, env));
}

void render_release_focus_object(KingdomsShot& shot, ShotEnv& env) {
    EndingShots ending{{env.pool}, env};
    shared::retire(ending, shot);
}

void sim_compact_shots(ShotEnv& env) {
    EndingShots ending{{need(env.pool, "shot_pool")}, env};
    shared::compact(ending);
}

void sim_alloc_weapon_array(ShotPool& pool) {
    std::fill(pool.shots.begin(), pool.shots.end(), KingdomsShot{});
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
    const int32_t span = wrap_add(scaled, scaled);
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
    const int32_t dx = wrap_sub(point[0], unit.pos_x);
    const int32_t dz = wrap_sub(point[2], unit.pos_z);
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
