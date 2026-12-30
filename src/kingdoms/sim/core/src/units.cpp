// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Placing a unit, filling its slot, spawning one from a message, and removing one.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/rand15.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/orders/construction_orders.hpp"
#include "oa/sim/unit_slots_shared.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::core {
namespace {

using units::MotionStore;
using units::UnitEnv;
using units::UnitMotion;
using units::UnitSpawnMessage;

/// Seats the occupied walk considers. The absent seat is a separate check.
constexpr int walked_seats = 10;

/// Index stored for a seat that is not one of the ten players.
constexpr uint8_t absent_seat = 10;

/// Status values a playing seat may hold.
constexpr uint8_t status_one = 1;
constexpr uint8_t status_two = 2;
constexpr uint8_t status_three = 3;

/// Phase id stored after a seat of finished units is visited.
constexpr int32_t finished_phase = 0x1b;

/// Cleared when a slot is filled.
constexpr uint32_t unit_place_clear = 0x00000100u;

/// Keeps every flag except structure, dying, and the held bit, before structure is written.
constexpr uint32_t keep_without_structure = 0xedffefffu;

/// Keeps every flag except the armed bit.
constexpr uint32_t keep_without_armed = 0xf7ffffffu;

/// Keeps every flag except the air-base bit.
constexpr uint32_t keep_without_airbase = 0xfbffffffu;

/// How far the weapon trait moves to become the armed flag.
constexpr int armed_shift = 11;

/// How far the air-base trait moves to become the air-base flag.
constexpr int airbase_shift = 17;

/// Clears the low four bits of the flag tail.
constexpr uint32_t flag_tail_low_clear = 0xfffffff0u;

/// Keeps the low 30 flag bits while a weapon selection is written.
constexpr uint32_t weapon_low_keep = 0x3fffffffu;

/// Capability bits that move into the weapon selection.
constexpr uint32_t weapon_capability_bits = 0xf8000000u;

/// How far those capability bits move.
constexpr int weapon_capability_shift = 3;

/// Which of the three weapons the capability names.
constexpr int weapon_index_shift = 27;
constexpr uint32_t weapon_index_mask = 3u;

/// Flags kept when a new unit's standing state is written, then the bits that are set.
constexpr uint32_t creation_keep = 0xffff7de1u;
constexpr uint32_t creation_set = 0x4021u;

/// Standing-order fields, cleared before the trait bits are written.
constexpr uint32_t move_order_keep = 0xfffcffffu;
constexpr uint32_t fire_order_keep = 0xfff3ffffu;
constexpr uint32_t unit_order_keep = 0xffcfffffu;
constexpr uint32_t cloak_order_keep = 0xff3ffdffu;
constexpr int order_bit_shift = 16;
constexpr int cloak_bit_shift = 3;

/// Flag bits a removed unit's slot does not keep: alive, dying, and bits 4 and 5.
constexpr uint32_t removal_clears = OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_DYING | 0x30u;

/// Reference to the first type record, held by an empty slot.
constexpr oa_ref32 first_definition = 0;

/// High half of the script byte, kept when a slot is filled.
constexpr uint8_t script_high_keep = 0xf0u;

/// Weapon slots filled on a new unit.
constexpr int32_t weapon_slot_count = 3;

/// Piece value stored when nothing is attached.
constexpr int8_t unset_piece = -1;

/// Bound of the word stored beside the heading.
constexpr uint32_t drawn_word_bound = 0x10000u;

/// Credit seat stored on a new unit, and the seat that means "no credit".
constexpr uint8_t no_credit_seat = 10;

/// Definition limit that means the type is not counted.
constexpr int32_t unlimited_type = -1;

/// Low two flag bits replaced from the placement or the message.
constexpr uint32_t flag_low_mask = 3u;

/// Added before a spread is shifted and scaled.
constexpr int32_t spread_bias = 900;

/// Bits the spread shift keeps. A wider sum loses the bits that move out.
constexpr int spread_shift = 16;

/// Nearest double to one thousandth.
constexpr double spread_thousandth = 0.001;

/// Draw bound for a scaled spread: results are 0 through 200.
constexpr uint32_t spread_draw_bound = 201u;

/// Factor and adjustment that recover a spread from the scaled value.
constexpr int32_t unscale_factor = 0x3e80000;
constexpr uint32_t unscale_adjust = 0xfc7c8000u;

/// Half turn added when a placed unit's heading is chosen.
constexpr uint16_t heading_half_turn = 0x8000;

/// Footprint shift, bias, and coordinate shift that choose a map cell.
constexpr int cell_footprint_shift = 19;
constexpr uint32_t cell_bias = 0x80000u;
constexpr int cell_coord_shift = 20;

/// Saved cell stored on a new unit.
constexpr uint16_t unset_saved_cell = 0xd8f1;

/// Divisor of the slot draw.
constexpr int32_t slot_divisor = 0x8000;

/// Delay added to the simulation tick when the owner's sight is queued.
constexpr int32_t sight_stamp_delay = 60;

/// Send bit that withholds the experience tally.
constexpr uint8_t withhold_experience = 0x04u;

/// Mission-word results that call the hud.
constexpr int32_t mission_word_three = 3;
constexpr int32_t mission_word_two = 2;

/// Bytes available for one placement line, including the terminating NUL.
constexpr int log_bytes = 0x100;

/// Placement line. The seat index, then the unit key.
constexpr char log_format[] = "%d - %s\r\n";

/// High nibbles that ask for a feature after the tally.
constexpr uint8_t corpse_high = 0xe0;
constexpr uint8_t wreck_high = 0xf0;
constexpr uint8_t activity_high = 0x50;
constexpr uint8_t feature_high_nine = 0x90;
constexpr uint8_t high_nibble_mask = 0xf0;
constexpr uint8_t low_nibble_mask = 0x0f;

enum class StepKind { credit, loss, skip };

/// One entry per high nibble from 1 through 15. Nibble 0 skips.
constexpr StepKind step_kinds[] = {
    StepKind::credit,
    StepKind::credit,
    StepKind::credit,
    StepKind::skip,
    StepKind::loss,
    StepKind::skip,
    StepKind::credit,
    StepKind::credit,
    StepKind::skip,
    StepKind::skip,
    StepKind::skip,
    StepKind::skip,
    StepKind::loss,
    StepKind::credit,
    StepKind::credit,
};

template <typename Function>
Function require_call(Function function, const char* name) noexcept {
    if (function == nullptr)
        not_implemented(name);
    return function;
}

[[noreturn]] void list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

KingdomsGame& match_of(UnitEnv& env) noexcept {
    if (env.game == nullptr)
        not_implemented("match");
    return *env.game;
}

KingdomsPlayer& player_at(KingdomsGame& game, uint32_t seat) noexcept {
    const uint32_t index = seat & 0xffu;
    if (index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("unit seat");
    return game.players[index];
}

KingdomsPlayer& player_from_ref(KingdomsGame& game, oa_ref32 seat) noexcept {
    if (seat == 0 || seat > OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("unit seat");
    return game.players[seat - 1];
}

KingdomsUnit& unit_at(UnitEnv& env, uint32_t index) noexcept {
    if (env.units == nullptr || index >= static_cast<uint32_t>(env.unit_count))
        not_implemented("units");
    return env.units[index];
}

const KingdomsUnitDef& definition_at(UnitEnv& env, uint32_t type) noexcept {
    if (env.defs == nullptr || type >= static_cast<uint32_t>(env.def_count))
        not_implemented("unit def");
    return env.defs[type];
}

KingdomsPlayerPool& pool_at(UnitEnv& env, const KingdomsPlayer& player) noexcept {
    if (player.float_object == 0 || env.pools == nullptr ||
        player.float_object > static_cast<oa_ref32>(env.pool_count)) {
        not_implemented("pool");
    }
    return env.pools[player.float_object - 1];
}

KingdomsUnit& credit_at(UnitEnv& env, oa_ref32 credit) noexcept {
    if (credit == 0 || env.units == nullptr || credit > static_cast<oa_ref32>(env.unit_count))
        not_implemented("credit unit");
    return env.units[credit - 1];
}

uint32_t& generator(UnitEnv& env) noexcept {
    if (env.draw_state == nullptr)
        not_implemented("draw");
    return *env.draw_state;
}

bool alive_unit(const KingdomsUnit& unit) noexcept {
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
}

bool held_unit(const KingdomsUnit& unit) noexcept {
    return (unit.flags & orders::unit_held) != 0;
}

uint8_t team_for(UnitEnv& env, const KingdomsPlayer& local, uint8_t index) noexcept {
    if (index < static_cast<uint8_t>(walked_seats))
        return local.team_seat[index];
    if (env.sight == nullptr)
        not_implemented("team byte");
    return require_call(env.sight->team_byte, "team byte")(env.sight->context, local, index);
}

oa_ref32 weapon_at(const KingdomsUnitDef& def, uint32_t index) noexcept {
    if (index == 0)
        return def.weapon_1;
    if (index == 1)
        return def.weapon_2;
    return def.weapon_3;
}

int32_t cell_of(int32_t pos, int16_t footprint) noexcept {
    const uint32_t shifted = static_cast<uint32_t>(static_cast<int32_t>(footprint))
                             << cell_footprint_shift;
    const uint32_t moved = static_cast<uint32_t>(pos) - shifted + cell_bias;
    return static_cast<int32_t>(moved) >> cell_coord_shift;
}

int32_t slot_quotient(uint32_t draw, int32_t span) noexcept {
    const int64_t product =
        static_cast<int64_t>(static_cast<int32_t>(draw)) * static_cast<int64_t>(span);
    const int64_t quotient = product / slot_divisor;
    return static_cast<int32_t>(static_cast<uint32_t>(quotient));
}

void add_pool_term(float storage, KingdomsPlayerPool& pool, bool include_cap) noexcept {
    const float same = storage;
    pool.level = pool.level + same;
    pool.total = pool.total + static_cast<double>(same);
    if (!include_cap)
        return;
    const float again = storage;
    pool.cap = pool.cap + again;
}

void write_placement_log(UnitEnv& env, uint32_t seat_index, const KingdomsUnitDef& def) noexcept {
    if (env.calls.write_log == nullptr)
        return;
    char buffer[log_bytes];
    const int written = std::snprintf(buffer, sizeof buffer, log_format, seat_index, def.unitname);
    if (written < 0)
        return;
    const int length = written >= log_bytes ? log_bytes - 1 : written;
    env.calls.write_log(env.calls.context, buffer, length);
}

int32_t take_motion(MotionStore& store) noexcept {
    if (store.blocks == nullptr || store.free_ids == nullptr || store.free_count <= 0)
        list_full("unit motion");
    const int32_t id = store.free_ids[store.free_count - 1];
    --store.free_count;
    if (id < 1 || id > store.capacity)
        not_implemented("unit motion");
    return id;
}

void give_motion(MotionStore& store, int32_t id) noexcept {
    if (store.free_ids == nullptr || store.free_count >= store.capacity)
        list_full("unit motion");
    store.free_ids[store.free_count] = id;
    ++store.free_count;
}

UnitMotion& motion_block(MotionStore& store, int32_t id) noexcept {
    if (store.blocks == nullptr || id < 1 || id > store.capacity)
        not_implemented("unit motion");
    return store.blocks[id - 1];
}

void count_window(
    UnitEnv& env, const KingdomsPlayer& player, uint16_t type, int32_t& count
) noexcept {
    count = static_cast<int32_t>(oa::sim::unit_slots_shared::count_matching(
        player.units_begin, player.units_end, [&env, type](uint32_t index) {
            const KingdomsUnit& unit = unit_at(env, index);
            return alive_unit(unit) && !held_unit(unit) && unit.type_index == type;
        }
    ));
}

KingdomsUnit* pick_explicit(UnitEnv& env, const KingdomsPlayer& player, uint32_t slot) noexcept {
    const uint32_t index = slot & 0xffffu;
    if (env.units == nullptr)
        return nullptr;
    const auto picked = oa::sim::unit_slots_shared::explicit_slot(
        player.units_begin,
        player.units_end,
        static_cast<uint32_t>(env.unit_count),
        index,
        [&env](uint32_t at) { return alive_unit(unit_at(env, at)); }
    );
    return picked ? &env.units[*picked] : nullptr;
}

KingdomsUnit* pick_random(UnitEnv& env, const KingdomsPlayer& player, int32_t span) noexcept {
    if (env.slot_seed == nullptr)
        not_implemented("slot seed");
    const uint32_t draw = static_cast<uint32_t>(oa::base::rand15::draw15(*env.slot_seed));
    const int32_t quotient = slot_quotient(draw, span);
    const auto picked = oa::sim::unit_slots_shared::nth_free_slot(
        player.units_begin, player.units_end, static_cast<uint32_t>(quotient), [&env](uint32_t at) {
            return alive_unit(unit_at(env, at));
        }
    );
    return picked ? &env.units[*picked] : nullptr;
}

void merge_low_flags(KingdomsUnit& unit, uint32_t flag_merge) noexcept {
    uint32_t merged = unit.flags ^ flag_merge;
    merged &= flag_low_mask;
    unit.flags = merged ^ unit.flags;
}

void write_speed(UnitEnv& env, KingdomsUnit& unit, const KingdomsUnitDef& def) noexcept {
    if (def.max_velocity > 0) {
        const int32_t scaled = units::draw_scaled_spread(generator(env));
        const int64_t product =
            static_cast<int64_t>(scaled) * static_cast<int64_t>(def.max_velocity);
        const int64_t shifted = product >> spread_shift;
        unit.speed_limit = static_cast<int32_t>(static_cast<uint32_t>(shifted));
        return;
    }
    unit.speed_limit = def.max_velocity;
}

void finish_counts(
    UnitEnv& env,
    KingdomsPlayer& seat_player,
    KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    uint32_t seat_index
) noexcept {
    seat_player.unit_limit = static_cast<uint16_t>(seat_player.unit_limit + 1u);
    if ((def.trait_flags & OA_KINGDOMS_TRAIT_FEATURE) == 0)
        ++seat_player.units_built;
    require_call(env.calls.notify_placed, "notify_placed")(env.calls.context, unit);
    require_call(env.calls.mission_placed, "mission_placed")(env.calls.context, *env.game, unit);
    write_placement_log(env, seat_index, def);
}

/// Treats both zero and an unordered build remainder as finished.
[[nodiscard]] bool counts_as_zero(float value) noexcept {
    return !(value < 0.0f || value > 0.0f);
}

void apply_selector(
    UnitEnv& env, KingdomsUnit& unit, const KingdomsUnitDef& def, int32_t selector
) noexcept {
    if (selector == 0)
        return;
    require_call(env.calls.send_build_complete, "send_build_complete")(
        env.calls.context, unit, unit
    );
    if ((def.trait_flags & OA_KINGDOMS_TRAIT_ACTIVATE_WHEN_BUILT) != 0) {
        if (env.activity == nullptr)
            not_implemented("net_send_unit_activity");
        orders::net_send_unit_activity(unit, 1, 1, *env.activity);
    }
    if ((def.trait_flags & OA_KINGDOMS_TRAIT_FEATURE) != 0)
        orders::credit_built_feature(unit);
}

StepKind step_kind(uint8_t step) noexcept {
    const uint32_t nibble = static_cast<uint32_t>(step >> 4);
    if (nibble == 0 || nibble > static_cast<uint32_t>(sizeof step_kinds / sizeof step_kinds[0]))
        return StepKind::skip;
    return step_kinds[nibble - 1];
}

void credit_loss(UnitEnv&, KingdomsGame& game, KingdomsUnit&, KingdomsPlayer& owner) noexcept {
    const KingdomsPlayer& local = game.players[game.local_seat];
    if (owner.index >= OA_KINGDOMS_PLAYER_COUNT)
        not_implemented("unit seat");
    if (local.apply_block[owner.index] == 0)
        owner.losses = static_cast<uint16_t>(owner.losses + 1u);
}

void credit_kill(
    UnitEnv& env, KingdomsGame& game, KingdomsUnit& unit, KingdomsPlayer& owner
) noexcept {
    credit_loss(env, game, unit, owner);
    const bool skip_tally = unit.credit_seat == no_credit_seat ||
                            !counts_as_zero(unit.build_remaining) ||
                            unit.seat_byte == unit.credit_seat;
    if (!skip_tally) {
        if (unit.credit_seat > OA_KINGDOMS_PLAYER_COUNT)
            not_implemented("credit seat");
        KingdomsPlayer& credited = game.players[unit.credit_seat];
        credited.kills = static_cast<uint16_t>(credited.kills + 1u);
        const KingdomsUnitDef& def = definition_at(env, unit.def);
        if ((game.send_enable & withhold_experience) == 0) {
            credited.score = static_cast<uint32_t>(credited.score + def.experience);
        }
        add_pool_term(def.mogrium_bounty, pool_at(env, credited), false);
    }
    if (unit.credit_unit == 0)
        return;
    if (!counts_as_zero(unit.build_remaining))
        return;
    if (unit.seat_byte == unit.credit_seat)
        return;
    const KingdomsUnitDef& def = definition_at(env, unit.def);
    KingdomsUnit& killer = credit_at(env, unit.credit_unit);
    killer.kill_count = static_cast<uint16_t>(killer.kill_count + 1u);
    killer.experience =
        static_cast<int32_t>(static_cast<uint32_t>(killer.experience) + def.experience);
}

void release_motion(UnitEnv& env, KingdomsUnit& unit) noexcept {
    if (unit.motion == 0)
        return;
    UnitMotion& block = motion_block(env.motion, static_cast<int32_t>(unit.motion));
    if (auto* flyer = env.motion.local_flyer(block.navigator)) {
        flyer->prefix.kind = movement::navigator_kind_base;
    } else if (block.navigator != 0) {
        require_call(env.calls.release_navigator, "release_navigator")(
            env.calls.context, block.navigator, 1
        );
    }
    give_motion(env.motion, static_cast<int32_t>(unit.motion));
    unit.motion = 0;
}

[[nodiscard]] int32_t mission_word_of(UnitEnv& env) noexcept {
    if (env.mission == nullptr)
        not_implemented("mission word");
    return oa::data::mission_bind::campaign_kind(env.mission);
}

void on_count_zero(UnitEnv& env, KingdomsPlayer& owner) noexcept {
    const int32_t first = mission_word_of(env);
    if (first == mission_word_three) {
        require_call(env.calls.mission_word_three, "mission_word_three")(
            env.calls.context, owner.directplay_id
        );
    }
    const int32_t second = mission_word_of(env);
    if (second == mission_word_two) {
        require_call(env.calls.mission_word_two, "mission_word_two")(env.calls.context, owner);
    }
}

/// The owner of shared sight may differ from the owner of the unit.
struct SightTarget {
    const KingdomsPlayer& player;
    uint8_t* bytes = nullptr;
};

/// Resolve the same player and plane when adding and removing a sight disk.
SightTarget sight_target(
    const UnitEnv& env, KingdomsGame& game, const KingdomsUnit& unit, const KingdomsPlayer& owner
) {
    const auto ref = unit.sight.selected_seat;
    const auto& player = ref ? player_from_ref(game, ref) : owner;
    auto* plane = env.los_bytes;
    if (!plane && env.sight && ref)
        plane = env.sight->buffers.los[ref - 1];
    if (!plane || !env.sight_words)
        not_implemented("sight");
    return {player, plane};
}

void show_finished(UnitEnv& env, KingdomsGame& game, KingdomsUnit& unit, KingdomsPlayer& player) {
    if (env.settings == nullptr)
        not_implemented("settings");
    const auto target = sight_target(env, game, unit, player);
    map::clamp_height_above_sea(
        unit,
        target.player,
        target.bytes,
        game,
        *env.settings,
        env.sight_words,
        env.height_bytes,
        env.area_sight
    );
}

void mark_finished_phase(UnitEnv& env, KingdomsGame& game) {
    if (game.phase_timer.phase_marks == 0)
        return;
    phases::sim_accumulate_phase_cycles(game.phase_timer, finished_phase, env.phase);
}

/// Motion and footprint lookups share the same inclusive range of slots.
map::UnitWindow unit_window(UnitEnv& env) noexcept {
    if (env.units == nullptr || env.unit_count <= 0)
        not_implemented("units");
    return {env.units, env.units + (env.unit_count - 1)};
}

map::MapWorld map_world(UnitEnv& env) noexcept {
    const auto window = unit_window(env);
    auto world = env.map;
    world.game = env.game;
    world.units = window.begin;
    world.units_end = window.end;
    if (world.definitions == nullptr) {
        world.definitions = env.defs;
        world.definition_count = env.def_count;
    }
    return world;
}

void settle_and_link(UnitEnv& env, KingdomsUnit& unit, const KingdomsUnitDef& def) {
    map::map_settle_placed_height(*env.game, env.plots, unit, def, env.settle);
    map::map_link_unit_plot(unit, map_world(env), env.footprint);
}

void hide_sight(UnitEnv& env, KingdomsGame& game, KingdomsUnit& unit, KingdomsPlayer& owner) {
    if (owner.index == game.periodic_seat) {
        if (env.settings == nullptr)
            not_implemented("settings");
        if (env.sight_queue == nullptr)
            not_implemented("sight queue");
        if (env.sight == nullptr)
            not_implemented("queue_sight_stamp");
        visibility::queue_sight_stamp(
            unit, sight_stamp_delay, game, *env.settings, *env.sight_queue, *env.sight
        );
        return;
    }
    const auto target = sight_target(env, game, unit, owner);
    map::stamp_sight_disk(
        unit.sight,
        target.player,
        target.bytes,
        game,
        env.sight_words,
        env.height_bytes,
        0,
        0,
        env.area_sight
    );
}

} // namespace

namespace units {

movement::LocalFlyer* MotionStore::local_flyer(oa_ref32 ref) const noexcept {
    const auto base = paths.size() + remote_paths.size();
    if (ref <= base || ref - base > local_flyers.size())
        return nullptr;
    return &local_flyers[ref - base - 1];
}

movement::LocalNavigator MotionStore::local_navigator(oa_ref32 ref) const {
    if (auto* flyer = local_flyer(ref))
        return *flyer;
    if (!ref || ref > paths.size())
        not_implemented("local navigator");
    return paths[ref - 1];
}

int32_t unscale_spread(int32_t scaled) noexcept {
    const int64_t product = static_cast<int64_t>(scaled) * unscale_factor;
    const int64_t shifted = product >> spread_shift;
    const uint32_t sum = static_cast<uint32_t>(shifted) + unscale_adjust;
    return static_cast<int32_t>(static_cast<int16_t>(sum >> spread_shift));
}

int32_t scale_spread(int32_t spread) noexcept {
    const uint32_t sum = static_cast<uint32_t>(spread) + static_cast<uint32_t>(spread_bias);
    const uint32_t shifted = sum << spread_shift;
    const double scaled = static_cast<double>(static_cast<int32_t>(shifted)) * spread_thousandth;
    return oa::base::game_math::truncate_low32(scaled);
}

int32_t draw_scaled_spread(uint32_t& state) noexcept {
    const uint32_t draw = oa::base::game_math::random_bounded(state, spread_draw_bound);
    return scale_spread(static_cast<int32_t>(draw));
}

void walk_finished_units(UnitEnv& env, KingdomsPlayer& player) {
    KingdomsGame& game = match_of(env);
    const bool occupied_ready =
        player.occupied != 0 && (player.status == status_one || player.status == status_two);
    if (!occupied_ready) {
        if (game.local_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
            not_implemented("local seat");
        const uint8_t team = team_for(env, game.players[game.local_seat], player.index);
        if (team == 0)
            return;
    }
    if (player.units_begin > player.units_end)
        return;
    for (uint32_t index = player.units_begin;; ++index) {
        KingdomsUnit& unit = unit_at(env, index);
        if (alive_unit(unit) && !held_unit(unit) && counts_as_zero(unit.build_remaining)) {
            show_finished(env, game, unit, player);
        }
        if (index == player.units_end)
            return;
    }
}

void walk_occupied_seats(UnitEnv& env) {
    KingdomsGame& game = match_of(env);
    for (int seat = 0; seat < walked_seats; ++seat) {
        KingdomsPlayer& player = game.players[seat];
        const bool playing =
            player.occupied != 0 && (player.status == status_one || player.status == status_two ||
                                     player.status == status_three);
        if (!playing || player.index == absent_seat)
            continue;
        walk_finished_units(env, player);
        mark_finished_phase(env, game);
    }
}

void fill_unit_slot(
    UnitEnv& env, KingdomsUnit& unit, int32_t pos_x, int32_t pos_y, int32_t pos_z, int32_t selector
) {
    KingdomsGame& game = match_of(env);
    if (env.sight == nullptr)
        not_implemented("fill_sight_record");
    const KingdomsUnitDef& def = definition_at(env, unit.type_index);
    unit.heap_block = 0;
    uint32_t flags = unit.flags | OA_KINGDOMS_UNIT_ALIVE;
    const uint32_t structure = def.bmcode == 0 ? OA_KINGDOMS_UNIT_STRUCTURE : 0u;
    flags = (flags & keep_without_structure) | structure;
    unit.flags = flags;
    unit.def = unit.type_index;
    unit.footprint_x = def.footprint_x;
    unit.footprint_z = def.footprint_z;

    flags = unit.flags;
    flags = (flags & keep_without_armed) |
            ((def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) << armed_shift);
    unit.flags = flags;
    flags = (flags & keep_without_airbase) |
            ((def.trait_flags & OA_KINGDOMS_TRAIT_AIRBASE) << airbase_shift);
    unit.flags = flags;
    unit.flag_tail &= flag_tail_low_clear;

    const uint32_t capability = def.capability_flags;
    const uint32_t weapon_field = capability & OA_KINGDOMS_CAP_DEFAULT_WEAPON;
    const bool selectable = (def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0 &&
                            (capability & OA_KINGDOMS_CAP_WEAPON_SWITCHING) != 0 &&
                            weapon_field < OA_KINGDOMS_CAP_DEFAULT_WEAPON;
    flags = unit.flags;
    if (selectable) {
        const uint32_t index = (capability >> weapon_index_shift) & weapon_index_mask;
        if (weapon_at(def, index) != 0) {
            flags = ((capability & weapon_capability_bits) << weapon_capability_shift) |
                    (flags & weapon_low_keep);
        } else {
            flags |= OA_KINGDOMS_UNIT_WEAPON_SELECT;
        }
    } else {
        flags |= OA_KINGDOMS_UNIT_WEAPON_SELECT;
    }
    unit.flags = flags;

    if (selector == 0) {
        unit.build_remaining = 1.0f;
        unit.health = 0;
    } else {
        unit.build_remaining = 0.0f;
        unit.health = static_cast<int16_t>(static_cast<uint16_t>(def.max_damage));
    }
    unit.health_extra = 0;
    unit.experience = 0;
    unit.level_override = 0.0f;
    unit.attack_scale = 1.0f;
    unit.armor_scale = 1.0f;
    unit.script_bits = static_cast<uint8_t>(unit.script_bits & script_high_keep);
    flags = (unit.flags & creation_keep) | creation_set;
    unit.flags = flags;
    unit.trigger_bits = 0;
    unit.pos_x = pos_x;
    unit.place_mark_a = 0;
    unit.place_mark_b = 0;
    unit.activity = 0;
    unit.pos_y = pos_y;
    unit.callback_cleared = 0;
    unit.pitch = 0;
    unit.pos_z = pos_z;
    unit.cell[0] = static_cast<int16_t>(cell_of(pos_x, unit.footprint_x));
    unit.cell[1] = static_cast<int16_t>(cell_of(pos_z, unit.footprint_z));

    const uint32_t angle_bound = def.build_angle;
    const uint32_t heading_draw = oa::base::game_math::random_bounded(generator(env), angle_bound);
    const uint16_t half_angle = static_cast<uint16_t>(def.build_angle >> 1);
    const uint16_t turned = static_cast<uint16_t>(def.orientation - half_angle);
    unit.bank = 0;
    unit.heading = static_cast<uint16_t>(heading_draw + turned + heading_half_turn);
    unit.attach_extra = 0;
    unit.occupy_follow = 0;
    unit.flags &= ~unit_place_clear;

    for (int32_t slot = 0; slot < weapon_slot_count; ++slot) {
        require_call(env.calls.clear_weapon_words, "clear_weapon_words")(
            env.calls.context, unit, slot
        );
        require_call(env.calls.ready_weapon_slot, "ready_weapon_slot")(
            env.calls.context, unit, slot
        );
    }

    unit.dirty_bits = 0;
    unit.kill_count = 0;
    unit.credit_unit = 0;
    unit.credit_seat = no_credit_seat;
    flags = unit.flags & move_order_keep;
    flags |= (def.trait_flags & OA_KINGDOMS_TRAIT_STANDING_MOVE) << order_bit_shift;
    unit.flags = flags;
    flags = unit.flags & fire_order_keep;
    flags |= (def.trait_flags & OA_KINGDOMS_TRAIT_STANDING_FIRE) << order_bit_shift;
    unit.flags = flags;
    flags = unit.flags & unit_order_keep;
    flags |= (def.trait_flags & OA_KINGDOMS_TRAIT_STANDING_ORDER) << order_bit_shift;
    unit.flags = flags;
    flags = unit.flags & cloak_order_keep;
    flags |= (def.trait_flags & OA_KINGDOMS_TRAIT_INIT_CLOAKED) << cloak_bit_shift;
    unit.flags = flags;

    unit.mana_current = 0.0f;
    unit.mana_max = def.max_mana;
    unit.attach_piece = unset_piece;
    unit.drawn_word = static_cast<uint16_t>(
        oa::base::game_math::random_bounded(generator(env), drawn_word_bound)
    );
    require_call(env.calls.assign_squad, "assign_squad")(env.calls.context, unit, 0);
    visibility::fill_sight_record(unit, def, game, *env.sight);
    unit.track_count = 0;
    unit.stage = 0;
    unit.saved_cell_x = unset_saved_cell;
    unit.saved_cell_z = unset_saved_cell;
}

void attach_unit_motion(UnitEnv& env, KingdomsUnit& unit) {
    const int32_t id = take_motion(env.motion);
    UnitMotion& block = motion_block(env.motion, id);
    movement::UnitLinks links{};
    links.definition = &definition_at(env, unit.def);
    links.seat = &player_from_ref(match_of(env), unit.seat);
    auto offer = env.offer;
    const bool ground = !(links.definition->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY);
    const bool remote = links.seat->occupied && links.seat->status == 3;
    const auto index = static_cast<std::size_t>(id - 1);
    oa_ref32 navigator = 0;
    const auto select = [&](auto pool, auto*& target, size_t base) {
        if (pool.empty())
            return;
        if (index >= pool.size())
            not_implemented("motion path storage");
        target = &pool[index];
        navigator = static_cast<oa_ref32>(base + id);
    };
    if (ground) {
        if (remote)
            select(env.motion.remote_paths, offer.remote, env.motion.paths.size());
        else
            select(env.motion.paths, offer.path, 0);
    } else {
        const auto base = env.motion.paths.size() + env.motion.remote_paths.size();
        if (remote)
            select(
                env.motion.remote_flyers, offer.remote_flyer, base + env.motion.local_flyers.size()
            );
        else
            select(env.motion.local_flyers, offer.local_flyer, base);
    }
    movement::sim_init_motion(block, unit, links, offer, unit_window(env), env.navigator_hooks);
    if (navigator)
        block.navigator = navigator;
    // Start level even when a hoverer takes over a recently used motion slot.
    if (links.definition->trait_flags & OA_KINGDOMS_TRAIT_CAN_HOVER)
        block.moved_tick = match_of(env).sim_tick - map::hover_rest_ticks;
    unit.motion = static_cast<oa_ref32>(id);
}

void prepare_placed_unit(
    UnitEnv& env,
    KingdomsUnit& unit,
    uint32_t type,
    int32_t pos_x,
    int32_t pos_y,
    int32_t pos_z,
    int32_t selector
) {
    if (env.shots == nullptr)
        not_implemented("attach_weapon_slots");
    unit.type_index = static_cast<uint16_t>(type);
    fill_unit_slot(env, unit, pos_x, pos_y, pos_z, selector);
    require_call(env.calls.bind_script, "bind_script")(env.calls.context, unit);
    combat::attach_weapon_slots(unit, *env.shots);
    const KingdomsUnitDef& def = definition_at(env, unit.type_index);
    if (def.bmcode == 1)
        attach_unit_motion(env, unit);
}

KingdomsUnit* sim_place_unit(
    UnitEnv& env,
    uint32_t seat,
    uint32_t type,
    int32_t pos_x,
    int32_t pos_y,
    int32_t pos_z,
    int32_t selector,
    uint32_t flag_merge,
    uint32_t slot,
    int32_t count_gate,
    int32_t pool_flag
) {
    KingdomsGame& game = match_of(env);
    const uint32_t seat_index = seat & 0xffu;
    KingdomsPlayer& player = player_at(game, seat_index);
    const uint16_t type_id = static_cast<uint16_t>(type);
    if (type_id == 0)
        return nullptr;
    if (static_cast<int32_t>(type_id) >= game.unit_def_count)
        return nullptr;
    const KingdomsUnitDef& def = definition_at(env, type_id);
    if ((def.trait_flags & OA_KINGDOMS_TRAIT_ACCEPTED) == 0)
        return nullptr;

    const bool unlimited = static_cast<int32_t>(def.total_allowed) == unlimited_type;
    const bool skip_count =
        unlimited && (count_gate == 0 || seat_index >= absent_seat || player.units_live == 0);
    if (!skip_count) {
        int32_t count = 0;
        count_window(env, player, type_id, count);
        if (!unlimited && count >= static_cast<int32_t>(def.total_allowed))
            return nullptr;
        if (count_gate != 0) {
            const int32_t allowed = require_call(env.calls.seat_type_limit, "seat_type_limit")(
                env.calls.context, seat, type, count
            );
            if (allowed == 0)
                return nullptr;
        }
    }

    const uint32_t per_player = static_cast<uint16_t>(game.units_per_player);
    const uint32_t live_count = player.unit_limit;
    if (per_player == live_count)
        return nullptr;
    const int32_t span = static_cast<int32_t>(per_player - live_count);

    KingdomsUnit* chosen = nullptr;
    if ((slot & 0xffffu) == 0)
        chosen = pick_random(env, player, span);
    else
        chosen = pick_explicit(env, player, slot);
    if (chosen == nullptr)
        return nullptr;

    prepare_placed_unit(env, *chosen, type, pos_x, pos_y, pos_z, selector);
    merge_low_flags(*chosen, flag_merge);
    const KingdomsUnitDef& placed = definition_at(env, chosen->type_index);
    write_speed(env, *chosen, placed);
    settle_and_link(env, *chosen, placed);
    require_call(env.calls.send_unit_spawn, "send_unit_spawn")(env.calls.context, *chosen);
    apply_selector(env, *chosen, placed, selector);
    finish_counts(env, player, *chosen, placed, seat_index);
    if (pool_flag != 0) {
        KingdomsPlayer& owner = player_from_ref(game, chosen->seat);
        add_pool_term(placed.mogrium_storage, pool_at(env, owner), true);
    }
    return chosen;
}

void sim_vacate_slot(UnitEnv& env, uint16_t slot) {
    if (!slot || !env.units || slot >= env.unit_count)
        return;
    KingdomsUnit& unit = env.units[slot];
    if (alive_unit(unit) && !(unit.flags & OA_KINGDOMS_UNIT_DYING))
        require_call(env.calls.send_unit_death, "send_unit_death")(env.calls.context, unit, 0);
    if (alive_unit(unit))
        sim_remove_unit(env, unit);
}

KingdomsUnit* net_handle_unit_spawn(UnitEnv& env, uint8_t seat, const UnitSpawnMessage& message) {
    KingdomsGame& game = match_of(env);
    if (seat >= static_cast<uint8_t>(walked_seats))
        return nullptr;
    KingdomsPlayer& player = game.players[seat];
    const bool playing =
        player.occupied != 0 && (player.status == status_one || player.status == status_two ||
                                 player.status == status_three);
    if (!playing || player.index == absent_seat)
        return nullptr;
    if (message.slot == 0)
        return nullptr;
    if (env.units == nullptr || message.slot >= static_cast<uint16_t>(env.unit_count))
        return nullptr;
    KingdomsUnit& unit = env.units[message.slot];
    if (alive_unit(unit)) {
        if ((unit.flags & OA_KINGDOMS_UNIT_DYING) != 0)
            sim_remove_unit(env, unit);
        else
            require_call(env.calls.send_unit_death, "send_unit_death")(env.calls.context, unit, 0);
    }
    prepare_placed_unit(env, unit, message.type, message.pos_x, message.pos_y, message.pos_z, 0);
    merge_low_flags(unit, message.flag_bits);
    unit.speed_limit = message.speed;
    const KingdomsUnitDef& placed = definition_at(env, unit.type_index);
    settle_and_link(env, unit, placed);
    player.unit_limit = static_cast<uint16_t>(player.unit_limit + 1u);
    if ((placed.trait_flags & OA_KINGDOMS_TRAIT_FEATURE) == 0)
        ++player.units_built;
    require_call(env.calls.mission_placed, "mission_placed")(env.calls.context, game, unit);
    write_placement_log(env, seat, placed);
    return &unit;
}

void sim_remove_unit(UnitEnv& env, KingdomsUnit& unit) {
    if (!alive_unit(unit))
        return;
    KingdomsGame& game = match_of(env);
    if (game.local_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("local seat");
    KingdomsPlayer& owner = player_from_ref(game, unit.seat);
    hide_sight(env, game, unit, owner);
    require_call(env.calls.mission_removed, "mission_removed")(env.calls.context, game, unit);
    require_call(env.calls.notify_removed, "notify_removed")(env.calls.context, unit);
    if (unit.carrier != 0) {
        require_call(env.calls.send_carry_link, "send_carry_link")(
            env.calls.context, unit, 0, -1, 1, 0
        );
    }
    map::map_unlink_unit_plot(unit, map_world(env), env.footprint);

    const StepKind kind = step_kind(unit.step_code);
    if (kind == StepKind::credit)
        credit_kill(env, game, unit, owner);
    else if (kind == StepKind::loss)
        credit_loss(env, game, unit, owner);

    const uint8_t high = static_cast<uint8_t>(unit.step_code & high_nibble_mask);
    if (high == corpse_high) {
        require_call(env.calls.place_feature, "place_feature")(env.calls.context, unit, 0, 0, 1, 0);
    }
    if (high == wreck_high) {
        require_call(env.calls.place_feature, "place_feature")(env.calls.context, unit, 0, 0, 0, 1);
    }
    if (unit.activity_gate > 0 && counts_as_zero(unit.build_remaining) &&
        (game.link_flags & OA_KINGDOMS_LINK_LOCAL_LOST) == 0) {
        const int32_t high_is_five = high == activity_high ? 1 : 0;
        require_call(env.calls.notify_activity, "notify_activity")(
            env.calls.context, unit, high_is_five
        );
    }
    if ((unit.step_code & low_nibble_mask) != 0) {
        const int32_t not_nine = high != feature_high_nine ? 1 : 0;
        require_call(env.calls.place_feature, "place_feature")(
            env.calls.context, unit, unit.step_code & low_nibble_mask, not_nine, 0, 0
        );
    }

    // Unit slots have no separate storage for this block.
    unit.heap_block = 0;
    if (unit.script != 0) {
        require_call(env.calls.release_script, "release_script")(env.calls.context, unit, 1);
        unit.script = 0;
    }
    if (unit.script_machine != 0) {
        require_call(env.calls.release_script_machine, "release_script_machine")(
            env.calls.context, unit.script_machine
        );
        unit.script_machine = 0;
    }
    release_motion(env, unit);

    oa::sim::unit_slots_shared::clear_slot(unit, removal_clears, first_definition);
    const auto count = oa::sim::unit_slots_shared::release_from_owner(owner.unit_limit);
    owner.unit_limit = count.left;
    if (count.last)
        on_count_zero(env, owner);
}

void sim_effect_column(const map::CellPoint&, int32_t, int32_t, int32_t) noexcept {
    // The game accepts the column request and returns without changing the world.
}

} // namespace units

void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::sim::core
