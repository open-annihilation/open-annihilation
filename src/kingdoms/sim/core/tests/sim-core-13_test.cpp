// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A full unit state, hostile seats, shutting a match down, and one frame.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/map/areas.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/paths.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerInfo;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::core::remote::BitCursor;
using oa::kingdoms::sim::core::session::ApplyHooks;
using oa::kingdoms::sim::core::session::CarryLink;
using oa::kingdoms::sim::core::session::FrameClock;
using oa::kingdoms::sim::core::session::PhaseHooks;
using oa::kingdoms::sim::core::session::PumpHooks;
using oa::kingdoms::sim::core::session::SeatInfoHooks;
using oa::kingdoms::sim::core::session::ShutdownHooks;
using oa::kingdoms::sim::core::session::format_clock_text;
using oa::kingdoms::sim::core::session::sim_apply_full_unit_state;
using oa::kingdoms::sim::core::session::sim_local_has_no_enemy;
using oa::kingdoms::sim::core::session::sim_local_unit_limit_zero;
using oa::kingdoms::sim::core::session::sim_local_unit_limit_zero_after_warmup;
using oa::kingdoms::sim::core::session::sim_no_active_enemy_after_warmup;
using oa::kingdoms::sim::core::session::sim_pump_match_frame;
using oa::kingdoms::sim::core::session::sim_set_match_phase_3;
using oa::kingdoms::sim::core::session::sim_shutdown_match;
using oa::kingdoms::sim::core::session::FrameStep;
namespace session = oa::kingdoms::sim::core::session;
namespace tick = oa::kingdoms::sim::core::tick;
namespace orders = oa::kingdoms::sim::orders;
namespace units = oa::kingdoms::sim::core::units;

struct ScriptWord {
    uint32_t kept = 3;
    uint32_t cleared = 7;
};

struct Hold {
    KingdomsGame game{};
    KingdomsUnit units[8]{};
    KingdomsUnitDef defs[4]{};
    KingdomsPlayerInfo infos[11]{};
    oa::kingdoms::sim::movement::Motion motion{};
    ScriptWord scripts[8]{};
    uint32_t draw = 1;
    oa::kingdoms::sim::combat::ShotEnv shots{};
    oa::kingdoms::sim::visibility::SightHooks sight{};
    units::UnitEnv env{};
    oa::kingdoms::KingdomsMatchSettings settings{};
    uint8_t los_byte = 0;
    uint16_t sight_word = 0;
    uint32_t grid_link = 0;
    oa::kingdoms::sim::visibility::SightQueue queue{};
    units::MissionHeader mission{};
};

Hold hold;

template <int N>
struct Log {
    const char* names[N]{};
    int count = 0;

    void add(const char* name) {
        if (count < N)
            names[count] = name;
        ++count;
    }

    [[nodiscard]] int times(const char* name) const {
        int found = 0;
        const int stop = count < N ? count : N;
        for (int i = 0; i < stop; ++i) {
            if (std::strcmp(names[i], name) == 0)
                ++found;
        }
        return found;
    }
};

void expect_log(const Log<24>& log, const char* const* want, int count) {
    OA_CHECK(log.count == count);
    for (int i = 0; i < count && i < log.count && i < 24; ++i)
        OA_CHECK(std::strcmp(log.names[i], want[i]) == 0);
}

uint32_t word_bit(uint32_t word, uint32_t bit) {
    return word & bit;
}

uint32_t float_bits(float value) {
    return std::bit_cast<uint32_t>(value);
}

float bits_float(uint32_t bits) {
    return std::bit_cast<float>(bits);
}

struct Stream {
    uint32_t words[48]{};
    int at = 0;

    void put(uint32_t value, int width) {
        for (int i = 0; i < width; ++i) {
            if (((value >> i) & 1u) != 0)
                words[at / 32] |= 1u << (at % 32);
            ++at;
        }
    }
};

uint32_t low_mask(uint32_t width) {
    if (width >= 32u)
        return 0xffffffffu;
    return (1u << width) - 1u;
}

uint32_t read_bits_impl(BitCursor& cursor, int32_t width) {
    const uint32_t bit = static_cast<uint32_t>(cursor.bit_index);
    const uint32_t wide = static_cast<uint32_t>(width);
    if (bit + wide < 32u) {
        const uint32_t value = (cursor.words[cursor.word_index] >> bit) & low_mask(wide);
        cursor.bit_index = static_cast<int32_t>(bit + wide);
        return value;
    }
    if (bit == 0u && wide >= 32u) {
        const uint32_t value = cursor.words[cursor.word_index];
        cursor.word_index += 1;
        cursor.bit_index = 0;
        return value;
    }
    const uint32_t remain = 32u - bit;
    const uint32_t low = cursor.words[cursor.word_index] >> bit;
    cursor.word_index += 1;
    const uint32_t high_width = wide - remain;
    const uint32_t high = cursor.words[cursor.word_index] & low_mask(high_width);
    cursor.bit_index = static_cast<int32_t>(high_width);
    return low | (high << remain);
}

int32_t read_signed_impl(BitCursor& cursor, int32_t width) {
    uint32_t value = read_bits_impl(cursor, width);
    const auto wide = static_cast<uint32_t>(width);
    if (wide > 0u && wide < 32u && (value & (1u << (wide - 1u))) != 0u)
        value |= ~0u << wide;
    return static_cast<int32_t>(value);
}

struct ApplyTrace {
    int reads = 0;
    int signed_reads = 0;
    uint8_t notices[2]{};
    int notice_n = 0;
    KingdomsUnit* death_unit = nullptr;
    int reparent_n = 0;
    uint32_t reparent_flag = 0;
    CarryLink saved_link{};
    int death_n = 0;
    uint32_t death_code = 0xffffffffu;
    int motion_n = 0;
    bool null_motion = false;
};

ApplyTrace g_apply;

void clear_apply() {
    g_apply = {};
}

uint32_t apply_read_bits(void*, BitCursor& cursor, int32_t width) {
    OA_CHECK(width >= 0 && width <= 32);
    g_apply.reads += 1;
    return read_bits_impl(cursor, width);
}

int32_t apply_read_signed(void*, BitCursor& cursor, int32_t width) {
    g_apply.signed_reads += 1;
    return read_signed_impl(cursor, width);
}

void apply_clear_word(void*, KingdomsUnit& unit) {
    const auto index = &unit - hold.units;
    if (index >= 0 && index < 8)
        hold.scripts[index].cleared = 0;
}

oa::kingdoms::sim::movement::Motion* apply_motion(void*, KingdomsUnit&) {
    g_apply.motion_n += 1;
    if (g_apply.null_motion)
        return nullptr;
    return &hold.motion;
}

void apply_reparent(void*, const CarryLink* link, uint32_t flag) {
    g_apply.reparent_n += 1;
    g_apply.reparent_flag = flag;
    if (link != nullptr)
        g_apply.saved_link = *link;
}

// A unit reference is 0x40 plus the unit's index in the test's pool, so a
// reference never equals the slot it names.
constexpr oa::kingdoms::oa_ref32 unit_ref_base = 0x40;

KingdomsUnit* apply_unit_at(void*, oa::kingdoms::oa_ref32 ref) {
    if (ref < unit_ref_base || ref - unit_ref_base >= 8u)
        return nullptr;
    return &hold.units[ref - unit_ref_base];
}

KingdomsPlayer* activity_player(void*, oa::kingdoms::oa_ref32 seat) {
    return seat == 0 ? &hold.game.players[0] : &hold.game.players[seat - 1];
}

void activity_notice(void*, uint32_t, const orders::ActivityNotice& notice) {
    if (g_apply.notice_n < 2)
        g_apply.notices[g_apply.notice_n] = notice.activity;
    ++g_apply.notice_n;
}

void on_death(void*, KingdomsUnit& unit, int32_t code) {
    g_apply.death_unit = &unit;
    g_apply.death_n += 1;
    g_apply.death_code = static_cast<uint32_t>(code);
}

void ignore_unit(void*, KingdomsUnit&) {
}

void ignore_unit_i(void*, KingdomsUnit&, int32_t) {
}

void ignore_game_unit(void*, KingdomsGame&, KingdomsUnit&) {
}

void ignore_tick(void*, oa::kingdoms::oa_ref32, uint32_t) {
}

void ignore_link(void*, KingdomsUnit&, uint32_t) {
}

uint32_t* ignore_grid(void*, KingdomsUnit&) {
    return &hold.grid_link;
}

void ignore_height(void*, KingdomsUnit&) {
}

void on_run_script(
    void*,
    oa::kingdoms::oa_ref32,
    const char*,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    int32_t
) {
}

ApplyHooks apply_hooks() {
    ApplyHooks hooks{};
    hooks.read_bits = apply_read_bits;
    hooks.read_signed_bits = apply_read_signed;
    hooks.clear_script_word = apply_clear_word;
    hooks.motion_record = apply_motion;
    hooks.reparent = apply_reparent;
    hooks.unit_at = apply_unit_at;
    hooks.activity.player_from_ref = activity_player;
    hooks.activity.walk_callbacks = ignore_unit_i;
    hooks.activity.start_script = [](void*, oa::kingdoms::oa_ref32, const char*, int32_t, int32_t) {
    };
    hooks.activity.send_notice = activity_notice;
    return hooks;
}

void install_calls() {
    auto& calls = hold.env.calls;
    calls.clear_weapon_words = ignore_unit_i;
    calls.ready_weapon_slot = ignore_unit_i;
    calls.assign_squad = ignore_unit_i;
    calls.bind_script = ignore_unit;
    calls.send_unit_spawn = ignore_unit;
    calls.mission_placed = ignore_game_unit;
    calls.send_unit_death = on_death;
    calls.mission_removed = ignore_game_unit;
    calls.notify_removed = ignore_unit;
    hold.shots.calls.run_script = on_run_script;
}

void wipe() {
    hold.game = {};
    for (auto& unit : hold.units)
        unit = {};
    for (auto& def : hold.defs)
        def = {};
    for (auto& info : hold.infos)
        info = {};
    hold.motion = {};
    for (auto& word : hold.scripts) {
        word.kept = 3;
        word.cleared = 7;
    }
    hold.draw = 1;
    hold.shots = {};
    hold.sight = {};
    hold.env = {};
    hold.env.game = &hold.game;
    hold.env.units = hold.units;
    hold.env.unit_count = 8;
    hold.env.defs = hold.defs;
    hold.env.def_count = 4;
    hold.env.draw_state = &hold.draw;
    hold.env.shots = &hold.shots;
    hold.env.sight = &hold.sight;
    hold.settings = {};
    hold.los_byte = 0;
    hold.sight_word = 0;
    hold.grid_link = 0;
    hold.queue = {};
    hold.mission = {};
    hold.env.settings = &hold.settings;
    hold.env.los_bytes = &hold.los_byte;
    hold.env.sight_words = &hold.sight_word;
    hold.env.sight_queue = &hold.queue;
    hold.env.mission = &hold.mission;
    hold.env.footprint.note_motion_tick = ignore_tick;
    hold.env.footprint.retarget_grid_link = ignore_link;
    hold.env.footprint.grid_link = ignore_grid;
    hold.env.footprint.stamp_class_grids = ignore_unit;
    hold.env.settle.settle_pieces = ignore_height;
    hold.shots.definitions.items = hold.defs;
    hold.shots.definitions.count = 4;
    hold.shots.game = &hold.game;
    install_calls();
    hold.game.type_id_bits = 16;
    hold.game.local_seat = 0;
    hold.defs[1].experience = 2;
    hold.defs[2].experience = 2;
    clear_apply();
}

void prepare_live(KingdomsUnit& unit) {
    unit = {};
    unit.flags = OA_KINGDOMS_UNIT_ALIVE | 3u;
    unit.type_index = 1;
    unit.def = 1;
    unit.slot_index = 7;
    unit.seat_byte = 2;
    unit.footprint_x = 0;
    unit.footprint_z = 0;
    // A zero footprint adds half a cell, then shifts the position down by 20.
    // 0x00ab0000 lands on cell 11 and 0x00120000 lands on cell 1.
    unit.cell[0] = 11;
    unit.cell[1] = 1;
    unit.health = static_cast<int16_t>(0x7777);
    unit.build_remaining = 1.0f;
    const auto index = &unit - hold.units;
    hold.scripts[index].kept = 3;
    hold.scripts[index].cleared = 7;
}

struct Body {
    bool speed = false;
    uint32_t speed_byte = 0x81u;
    uint32_t occupy = 3;
    bool carrier = false;
    uint32_t other = 1;
    uint32_t piece = 0x85u;
    uint32_t health = 0x9234u;
    uint32_t fraction = 0;
    uint32_t activity = 0x3cu;
    uint32_t level = 2;
    int level_bits = 4;
    bool motion = false;
    bool extra_level_bit = false;
};

void pack_body(Stream& stream, const Body& body) {
    stream.put(0x00abu, 16);
    stream.put(0x00cdu, 16);
    stream.put(0x0012u, 16);
    stream.put(0x10u, 8);
    stream.put(0x20u, 8);
    stream.put(0x30u, 8);
    if (body.speed)
        stream.put(body.speed_byte, 8);
    stream.put(body.occupy, 2);
    stream.put(body.carrier ? 1u : 0u, 1);
    if (body.carrier) {
        stream.put(body.other, 15);
        stream.put(body.piece, 8);
    }
    stream.put(body.health, 16);
    stream.put(body.fraction, 8);
    stream.put(body.activity, 8);
    stream.put(body.level, body.level_bits);
    if (body.extra_level_bit)
        stream.put(1u, 1);
    if (body.motion) {
        stream.put(0x80000001u, 32);
        stream.put(0x22222222u, 32);
        stream.put(0x33333333u, 32);
        stream.put(0x44444444u, 32);
        stream.put(1u, 1);
        stream.put(1u, 1);
    }
}

void apply_stream(KingdomsUnit& unit, Stream& stream, uint32_t experience_bits) {
    BitCursor cursor{stream.words, 0, 0};
    oa::kingdoms::sim::map::MapWorld world{};
    oa::kingdoms::sim::map::FootprintHooks footprints{};
    sim_apply_full_unit_state(
        hold.env, cursor, unit, experience_bits, world, footprints, apply_hooks()
    );
}

void apply_type(KingdomsUnit& unit, uint32_t type, int type_bits, bool skip, const Body& body) {
    Stream stream;
    stream.put(type, type_bits);
    stream.put(skip ? 1u : 0u, 1);
    if (!skip)
        pack_body(stream, body);
    apply_stream(unit, stream, static_cast<uint32_t>(body.level_bits));
}

void check_names() {
    const auto names = oa::kingdoms::sim::core::session::not_implemented_routines();
    OA_CHECK(names.empty());
}

void check_clock() {
    char out[64];
    format_clock_text(out, sizeof out, 25, 12, 16, 5, 8, 133, 0, 0, 0);
    OA_CHECK(std::strcmp(out, "Sun Sep 05 16:12:25 2033\n") == 0);
    format_clock_text(out, sizeof out, 16, 30, 18, 2, 11, 92, 5, 0, 0);
    OA_CHECK(std::strcmp(out, "Fri Dec 02 18:30:16 1992\n") == 0);
    format_clock_text(out, sizeof out, 30, 36, 17, 9, 3, 126, 2, 0, 0);
    OA_CHECK(std::strcmp(out, "Tue Apr 09 17:36:30 2026\n") == 0);
}

// Reference cases, generated: set mthpmwqpzn, 4 cases. Do not edit by hand.
enum EnemyBuffer : int8_t { enemy_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EnemyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EnemyCase {
    uint32_t game_placed{};
    uint16_t game_limit{};
    uint16_t game_last{};
    uint8_t game_allied{};
    uint16_t game_extra{};
    EnemyRef match_ref{};
    uint32_t result{};
};

inline constexpr EnemyCase enemy_cases[] = {
    {0u, 0u, 0u, 0u, 1u, {enemy_game, 0}, 0u},
    {1u, 8u, 0u, 0u, 1u, {enemy_game, 0}, 1u},
    {1u, 0u, 2u, 0u, 1u, {enemy_game, 0}, 0u},
    {1u, 0u, 2u, 1u, 1u, {enemy_game, 0}, 1u},
};
// End of reference cases mthpmwqpzn.

// Reference cases, generated: set kymktqpmxx, 3 cases. Do not edit by hand.
enum EmptySeatBuffer : int8_t { empty_seat_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EmptySeatRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EmptySeatCase {
    uint32_t game_placed{};
    uint16_t game_limit{};
    EmptySeatRef match_ref{};
    uint32_t result{};
};

inline constexpr EmptySeatCase empty_seat_cases[] = {
    {0u, 0u, {empty_seat_game, 0}, 0u},
    {1u, 0u, {empty_seat_game, 0}, 1u},
    {1u, 5u, {empty_seat_game, 0}, 0u},
};
// End of reference cases kymktqpmxx.

// Reference cases, generated: set xsjpxwjsvj, 5 cases. Do not edit by hand.
enum WarmBuffer : int8_t { warm_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WarmRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WarmCase {
    uint32_t game_tick{};
    uint32_t game_placed{};
    uint16_t game_limit{};
    WarmRef match_ref{};
    uint32_t result{};
};

inline constexpr WarmCase warm_cases[] = {
    {899u, 1u, 0u, {warm_game, 0}, 0u},
    {900u, 1u, 0u, {warm_game, 0}, 1u},
    {900u, 1u, 4u, {warm_game, 0}, 0u},
    {900u, 0u, 0u, {warm_game, 0}, 0u},
    {4294967295u, 1u, 0u, {warm_game, 0}, 1u},
};
// End of reference cases xsjpxwjsvj.

void check_leaves() {
    for (const auto& c : enemy_cases) {
        wipe();
        auto& local = hold.game.players[0];
        local.units_built = c.game_placed;
        local.unit_limit = c.game_limit;
        local.allied[9] = c.game_allied;
        hold.game.players[9].unit_limit = c.game_last;
        hold.game.players[10].unit_limit = c.game_extra;
        OA_CHECK(sim_local_has_no_enemy(hold.game) == c.result);
    }
    for (const auto& c : empty_seat_cases) {
        wipe();
        hold.game.players[0].units_built = c.game_placed;
        hold.game.players[0].unit_limit = c.game_limit;
        OA_CHECK(sim_local_unit_limit_zero(hold.game) == c.result);
    }
    for (const auto& c : warm_cases) {
        wipe();
        hold.game.sim_tick = c.game_tick;
        hold.game.players[0].units_built = c.game_placed;
        hold.game.players[0].unit_limit = c.game_limit;
        OA_CHECK(sim_local_unit_limit_zero_after_warmup(hold.game) == c.result);
    }
    wipe();
    KingdomsGame& game = hold.game;
    game.local_seat = 0;
    game.players[0].units_built = 1;
    game.players[0].unit_limit = 50;
    for (int seat = 1; seat < 10; ++seat)
        game.players[seat].unit_limit = 0;
    game.players[10].unit_limit = 9;
    OA_CHECK(sim_local_has_no_enemy(game) == 1u);

    game.players[9].unit_limit = 1;
    OA_CHECK(sim_local_has_no_enemy(game) == 0u);
    game.players[9].unit_limit = 0;
    game.players[3].unit_limit = 4;
    game.players[0].allied[3] = 1;
    OA_CHECK(sim_local_has_no_enemy(game) == 1u);
    game.players[0].units_built = 0;
    OA_CHECK(sim_local_has_no_enemy(game) == 0u);

    for (int seat = 0; seat < 11; ++seat)
        game.players[seat].unit_limit = 0;
    game.local_seat = 3;
    game.players[3].units_built = 1;
    game.players[3].unit_limit = 8;
    OA_CHECK(sim_local_has_no_enemy(game) == 1u);

    game = {};
    game.local_seat = 1;
    OA_CHECK(sim_local_unit_limit_zero(game) == 0u);
    game.players[1].units_built = 1;
    game.players[1].unit_limit = 0;
    OA_CHECK(sim_local_unit_limit_zero(game) == 1u);
    game.players[1].unit_limit = 4;
    OA_CHECK(sim_local_unit_limit_zero(game) == 0u);

    game.sim_tick = 899;
    game.players[1].unit_limit = 0;
    OA_CHECK(sim_local_unit_limit_zero_after_warmup(game) == 0u);
    game.sim_tick = 900;
    OA_CHECK(sim_local_unit_limit_zero_after_warmup(game) == 1u);
    game.sim_tick = 0xffffffffu;
    OA_CHECK(sim_local_unit_limit_zero_after_warmup(game) == 1u);
    game.sim_tick = 900;
    game.players[1].units_built = 0;
    OA_CHECK(sim_local_unit_limit_zero_after_warmup(game) == 0u);

    game = {};
    game.local_seat = 0;
    game.sim_tick = 900;
    game.players[0].units_built = 1;
    game.players[0].unit_limit = 4;
    OA_CHECK(sim_local_unit_limit_zero_after_warmup(game) == 0u);
    OA_CHECK(sim_local_has_no_enemy(game) == 1u);
}

KingdomsPlayerInfo* at_info(void*, const KingdomsPlayer& player) {
    const auto index = &player - hold.game.players;
    if (index < 0 || index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        return nullptr;
    return &hold.infos[index];
}

SeatInfoHooks seat_hooks() {
    SeatInfoHooks hooks{};
    hooks.info_at = at_info;
    return hooks;
}

uint32_t active_enemy(
    uint32_t tick,
    int seat,
    uint32_t occupied,
    uint8_t status,
    uint8_t index,
    uint8_t flags_hi,
    uint32_t units_built,
    uint16_t limit,
    uint8_t allied
) {
    wipe();
    KingdomsGame& game = hold.game;
    game.sim_tick = tick;
    game.local_seat = 0;
    game.players[seat].occupied = occupied;
    game.players[seat].status = status;
    game.players[seat].index = index;
    hold.infos[seat].flags_hi = flags_hi;
    game.players[seat].units_built = units_built;
    game.players[seat].unit_limit = limit;
    game.players[0].allied[seat] = allied;
    return sim_no_active_enemy_after_warmup(game, seat_hooks());
}

// Reference cases, generated: set zvxvvxxjmp, 9 cases. Do not edit by hand.
enum ActiveBuffer : int8_t { active_game, active_block };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ActiveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ActiveCase {
    uint32_t game_tick{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    ActiveRef game_info{};
    uint8_t game_allied{};
    uint32_t game_placed{};
    uint16_t game_limit{};
    uint8_t block_flags{};
    ActiveRef match_ref{};
    uint32_t result{};
};

inline constexpr ActiveCase active_cases[] = {
    {899u, 0u, 0u, 0u, {active_block, 0}, 0u, 0u, 0u, 0u, {active_game, 0}, 0u},
    {900u, 0u, 1u, 9u, {active_block, 0}, 0u, 0u, 1u, 0u, {active_game, 0}, 1u},
    {900u, 1u, 1u, 9u, {active_block, 0}, 1u, 0u, 0u, 0u, {active_game, 0}, 0u},
    {900u, 1u, 2u, 9u, {active_block, 0}, 0u, 1u, 1u, 0u, {active_game, 0}, 0u},
    {900u, 1u, 3u, 9u, {active_block, 0}, 1u, 1u, 1u, 0u, {active_game, 0}, 1u},
    {900u, 1u, 1u, 10u, {active_block, 0}, 0u, 0u, 0u, 0u, {active_game, 0}, 1u},
    {900u, 1u, 2u, 9u, {active_block, 0}, 0u, 0u, 1u, 1u, {active_game, 0}, 1u},
    {900u, 1u, 1u, 9u, {active_block, 0}, 0u, 1u, 0u, 0u, {active_game, 0}, 1u},
    {900u, 1u, 4u, 9u, {active_block, 0}, 0u, 1u, 1u, 0u, {active_game, 0}, 1u},
};
// End of reference cases zvxvvxxjmp.

void check_active_enemy() {
    for (const auto& c : active_cases) {
        OA_CHECK(
            active_enemy(
                c.game_tick,
                9,
                c.game_occupied,
                c.game_status,
                c.game_index,
                c.block_flags,
                c.game_placed,
                c.game_limit,
                c.game_allied
            ) == c.result
        );
    }
    OA_CHECK(active_enemy(899, 1, 1, 1, 0, 0, 0, 0, 0) == 0u);
    OA_CHECK(active_enemy(900, 1, 1, 1, 0, 0, 0, 0, 0) == 0u);
    OA_CHECK(active_enemy(900, 1, 1, 2, 0, 0, 0, 0, 0) == 0u);
    OA_CHECK(active_enemy(900, 1, 1, 3, 0, 0, 0, 0, 0) == 0u);
    OA_CHECK(active_enemy(900, 1, 0, 1, 0, 0, 0, 0, 0) == 1u);
    OA_CHECK(active_enemy(900, 1, 1, 0, 0, 0, 0, 0, 0) == 1u);
    OA_CHECK(active_enemy(900, 1, 1, 4, 0, 0, 0, 0, 0) == 1u);
    OA_CHECK(active_enemy(900, 1, 1, 1, 10, 0, 0, 0, 0) == 1u);
    OA_CHECK(active_enemy(900, 1, 1, 1, 0, 0x01, 0, 0, 0) == 1u);
    OA_CHECK(active_enemy(900, 1, 1, 1, 0, 0x02, 0, 0, 0) == 0u);
    OA_CHECK(active_enemy(900, 1, 1, 1, 0, 0, 1, 4, 1) == 1u);
    OA_CHECK(active_enemy(900, 1, 1, 1, 0, 0, 1, 4, 0) == 0u);
    OA_CHECK(active_enemy(900, 1, 1, 1, 0, 0, 1, 0, 0) == 1u);
    OA_CHECK(active_enemy(900, 0, 1, 1, 0, 0, 0, 0, 0) == 1u);
    OA_CHECK(active_enemy(900, 9, 1, 1, 0, 0, 0, 0, 0) == 0u);
    OA_CHECK(active_enemy(900, 10, 1, 1, 0, 0, 0, 0, 0) == 1u);
    OA_CHECK(active_enemy(0xffffffffu, 1, 1, 1, 0, 0, 0, 0, 0) == 0u);
}

// Reference cases, generated: set shtkwyvrrz, 5 cases. Do not edit by hand.
enum ApplyBuffer : int8_t { apply_game, apply_unit, apply_cursor, apply_words };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ApplyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ApplyCase {
    ApplyRef stream{};
    ApplyRef target{};
    uint32_t game_width{};
    uint32_t unit_flags{};
    ApplyRef cursor_data{};
    uint32_t words_first{};
    ApplyRef match_ref{};
    /// Index into apply_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into apply_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ApplyCase apply_cases[] = {
    {{apply_cursor, 0},
     {apply_unit, 0},
     16u,
     0u,
     {apply_words, 0},
     0u,
     {apply_game, 0},
     0,
     1,
     0,
     0},
    {{apply_cursor, 0},
     {apply_unit, 0},
     16u,
     16777216u,
     {apply_words, 0},
     0u,
     {apply_game, 0},
     1,
     1,
     0,
     1},
    {{apply_cursor, 0},
     {apply_unit, 0},
     16u,
     16777216u,
     {apply_words, 0},
     98304u,
     {apply_game, 0},
     2,
     1,
     1,
     0},
    {{apply_cursor, 0},
     {apply_unit, 0},
     31u,
     16777216u,
     {apply_words, 0},
     2147483649u,
     {apply_game, 0},
     3,
     1,
     1,
     0},
    {{apply_cursor, 0},
     {apply_unit, 0},
     32u,
     16777216u,
     {apply_words, 0},
     65536u,
     {apply_game, 0},
     4,
     1,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ApplyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ApplyChange apply_changes[] = {
    {apply_cursor, 8, 0x10},
    {apply_cursor, 8, 0x10},
    {apply_cursor, 8, 0x11},
    {apply_cursor, 4, 0x01},
    {apply_cursor, 4, 0x01},
};

enum ApplyCalled : uint8_t { apply_calls_send_death };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ApplyCall {
    ApplyCalled called{};
    uint8_t argument_count{};
    ApplyRef arguments[2]{};
    ApplyRef result{};
};

inline constexpr ApplyCall apply_calls[] = {
    {apply_calls_send_death, 2, {{apply_unit, 0}, {-1, 0}}, {-1, 0}},
    {apply_calls_send_death, 2, {{apply_unit, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases shtkwyvrrz.

void check_type_zero_and_skip() {
    for (const auto& c : apply_cases) {
        wipe();
        hold.game.type_id_bits = c.game_width;
        auto& target = hold.units[3];
        target.flags = c.unit_flags;
        const auto before = target;
        const uint32_t words[2]{c.words_first, 0};
        BitCursor cursor{words, 0, 0};
        sim_apply_full_unit_state(hold.env, cursor, target, 4, {}, {}, apply_hooks());
        OA_CHECK(std::memcmp(&target, &before, sizeof target) == 0);
        int word = 0;
        int bit = 0;
        for (unsigned i = 0; i < c.change_count; ++i) {
            const auto& change = apply_changes[c.first_change + i];
            OA_CHECK(change.buffer == apply_cursor);
            OA_CHECK(change.offset == 4 || change.offset == 8);
            (change.offset == 4 ? word : bit) = change.value;
        }
        OA_CHECK(cursor.word_index == word);
        OA_CHECK(cursor.bit_index == bit);
        OA_CHECK(static_cast<unsigned>(g_apply.death_n) == c.call_count);
        if (c.call_count != 0) {
            const auto& call = apply_calls[c.first_call];
            OA_CHECK(call.called == apply_calls_send_death);
            OA_CHECK(call.arguments[0].buffer == apply_unit && g_apply.death_unit == &target);
            OA_CHECK(g_apply.death_code == call.arguments[1].offset);
        }
    }
    wipe();
    KingdomsUnit& unit = hold.units[3];
    unit.flags = 0;
    apply_type(unit, 0, 16, false, Body{});
    OA_CHECK(g_apply.death_n == 0);
    OA_CHECK(g_apply.reads == 1);

    wipe();
    prepare_live(hold.units[3]);
    apply_type(hold.units[3], 0, 16, false, Body{});
    OA_CHECK(g_apply.death_n == 1);
    OA_CHECK(g_apply.death_code == 0u);
    OA_CHECK(word_bit(hold.units[3].flags, OA_KINGDOMS_UNIT_ALIVE) != 0u);

    wipe();
    prepare_live(hold.units[3]);
    hold.units[3].flags = OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_DYING;
    hold.units[3].seat = 1;
    hold.game.players[0].unit_limit = 5;
    hold.game.players[0].index = 4;
    hold.game.periodic_seat = 9;
    hold.game.local_seat = 0;
    apply_type(hold.units[3], 0, 16, false, Body{});
    OA_CHECK(word_bit(hold.units[3].flags, OA_KINGDOMS_UNIT_ALIVE) == 0u);
    OA_CHECK(hold.game.players[0].unit_limit == 4u);
    OA_CHECK(g_apply.death_n == 0);

    wipe();
    prepare_live(hold.units[3]);
    hold.game.type_id_bits = 32;
    apply_type(hold.units[3], 0x10000u, 32, false, Body{});
    OA_CHECK(g_apply.death_n == 1);
    OA_CHECK(g_apply.reads == 1);

    wipe();
    prepare_live(hold.units[3]);
    apply_type(hold.units[3], 1, 16, true, Body{});
    OA_CHECK(g_apply.reads == 1);
    OA_CHECK(g_apply.death_n == 0);
    OA_CHECK(static_cast<uint16_t>(hold.units[3].health) == 0x7777u);

    wipe();
    prepare_live(hold.units[3]);
    apply_type(hold.units[3], 0x8000u, 16, true, Body{});
    OA_CHECK(g_apply.reads == 1);
    OA_CHECK(g_apply.death_n == 0);
    OA_CHECK(static_cast<uint16_t>(hold.units[3].health) == 0x7777u);
}

void check_place() {
    wipe();
    KingdomsUnit& unit = hold.units[3];
    prepare_live(unit);
    unit.seat = 1;
    hold.game.players[0].occupied = 1;
    hold.game.players[0].status = 2;
    unit.activity = 0x81;
    apply_type(unit, 1, 16, false, Body{});
    OA_CHECK(unit.pos_x == static_cast<int32_t>(0x00ab0000));
    OA_CHECK(unit.pos_y == static_cast<int32_t>(0x00cd0000));
    OA_CHECK(unit.pos_z == static_cast<int32_t>(0x00120000));
    OA_CHECK(word_bit(unit.flags, 0x4000u) != 0u);
    OA_CHECK(unit.bank == 0x3000u);
    OA_CHECK(unit.heading == 0x1000u);
    OA_CHECK(unit.pitch == 0x2000u);
    OA_CHECK(unit.speed_limit == 0);
    OA_CHECK(static_cast<uint16_t>(unit.health) == 0x9234u);
    OA_CHECK(unit.activity == 0x3cu);
    OA_CHECK(unit.experience == 5);
    OA_CHECK(hold.scripts[3].cleared == 0u);
    OA_CHECK(hold.scripts[3].kept == 3u);
    OA_CHECK(g_apply.reads == 12);
    OA_CHECK(g_apply.notice_n == 2);
    OA_CHECK(g_apply.notices[0] == 0xbd);
    OA_CHECK(g_apply.notices[1] == 0x3c);
    // A zero build byte against a stored 1.0, as fraction_cases records it.
    OA_CHECK(word_bit(unit.flags, 0x800u) != 0u);
    OA_CHECK(float_bits(unit.build_remaining) == 0x00000000u);
}

void check_speed_and_level() {
    wipe();
    KingdomsUnit& unit = hold.units[3];
    prepare_live(unit);
    hold.defs[1].max_velocity = 1000;
    Body fast;
    fast.speed = true;
    apply_type(unit, 1, 16, false, fast);
    OA_CHECK(unit.speed_limit == 1028);
    OA_CHECK(g_apply.reads == 13);
    OA_CHECK(unit.experience == 5);

    wipe();
    prepare_live(hold.units[3]);
    hold.defs[1].max_velocity = -4;
    apply_type(hold.units[3], 1, 16, false, Body{});
    OA_CHECK(hold.units[3].speed_limit == -4);
    OA_CHECK(g_apply.reads == 12);
    OA_CHECK(hold.units[3].experience == 5);

    wipe();
    prepare_live(hold.units[3]);
    hold.units[3].experience = 99;
    hold.defs[1].special_flags = 0x10u;
    apply_type(hold.units[3], 1, 16, false, Body{});
    OA_CHECK(hold.units[3].experience == 99);

    wipe();
    prepare_live(hold.units[3]);
    hold.defs[1].experience = 10;
    Body stepped;
    stepped.level = 4;
    apply_type(hold.units[3], 1, 16, false, stepped);
    OA_CHECK(hold.units[3].experience == 45);

    wipe();
    prepare_live(hold.units[3]);
    Body narrow;
    narrow.level = 1;
    narrow.level_bits = 3;
    narrow.extra_level_bit = true;
    apply_type(hold.units[3], 1, 16, false, narrow);
    OA_CHECK(hold.units[3].experience == 3);
}

// The program's results, from the reader run with its seven called routines
// stubbed: a received byte against a stored fraction (bits), the fraction it
// leaves (bits) and whether it marks the unit with 0x800.
struct FractionCase {
    uint32_t byte{};
    uint32_t stored{};
    uint32_t left{};
    bool marked{};
};

constexpr FractionCase fraction_cases[] = {
    {0u, 0x00000000u, 0x00000000u, false},
    {0u, 0x3f800000u, 0x00000000u, true},
    {0u, 0x3f008081u, 0x00000000u, true},
    {0u, 0x7fc00000u, 0x7fc00000u, false},
    {1u, 0x00000000u, 0x3b808081u, true},
    {1u, 0x3f800000u, 0x3b808081u, true},
    {1u, 0x3f008081u, 0x3b808081u, true},
    {1u, 0x7fc00000u, 0x7fc00000u, false},
    {128u, 0x00000000u, 0x3f008081u, true},
    {128u, 0x3f800000u, 0x3f008081u, true},
    {128u, 0x3f008081u, 0x3f008081u, false},
    {128u, 0x7fc00000u, 0x7fc00000u, false},
    {255u, 0x00000000u, 0x3f800000u, true},
    {255u, 0x3f800000u, 0x3f800000u, true},
    {255u, 0x3f008081u, 0x3f800000u, true},
    {255u, 0x7fc00000u, 0x7fc00000u, false},
};

void check_fraction() {
    for (const auto& c : fraction_cases) {
        wipe();
        prepare_live(hold.units[3]);
        hold.units[3].build_remaining = bits_float(c.stored);
        Body body;
        body.fraction = c.byte;
        apply_type(hold.units[3], 1, 16, false, body);
        OA_CHECK(float_bits(hold.units[3].build_remaining) == c.left);
        OA_CHECK((word_bit(hold.units[3].flags, 0x800u) != 0u) == c.marked);
        OA_CHECK(hold.units[3].experience == 5);
        OA_CHECK(g_apply.reads == 12);
    }
}

void playing(int seat) {
    KingdomsPlayer& player = hold.game.players[seat];
    player.occupied = 1;
    player.status = 2;
    player.index = static_cast<uint8_t>(seat);
}

void check_spawn_and_carrier() {
    wipe();
    playing(2);
    KingdomsUnit& passed = hold.units[0];
    passed.slot_index = 2;
    passed.seat_byte = 2;
    passed.health = static_cast<int16_t>(0x7777);
    hold.units[2].health = static_cast<int16_t>(0x1111);
    apply_type(passed, 2, 16, false, Body{});
    OA_CHECK(static_cast<uint16_t>(hold.units[0].health) == 0x7777u);
    OA_CHECK(static_cast<uint16_t>(hold.units[2].health) == 0x9234u);
    OA_CHECK(hold.units[2].type_index == 2u);
    OA_CHECK(word_bit(hold.units[2].flags, 3u) == 3u);
    OA_CHECK(word_bit(hold.units[2].flags, OA_KINGDOMS_UNIT_ALIVE) != 0u);
    OA_CHECK(hold.units[2].speed_limit == 0);
    OA_CHECK(hold.units[2].bank == 0u);
    OA_CHECK(hold.units[2].activity == 0x3cu);
    OA_CHECK(hold.units[2].experience == 5);
    OA_CHECK(hold.scripts[2].cleared == 0u);
    OA_CHECK(hold.scripts[0].cleared == 7u);
    OA_CHECK(hold.game.players[2].unit_limit == 1u);
    OA_CHECK(hold.game.players[2].units_built == 1u);

    wipe();
    playing(2);
    hold.units[0].slot_index = 2;
    hold.units[0].seat_byte = 10;
    hold.units[0].health = static_cast<int16_t>(0x7777);
    apply_type(hold.units[0], 2, 16, false, Body{});
    OA_CHECK(static_cast<uint16_t>(hold.units[0].health) == 0x7777u);
    OA_CHECK(hold.scripts[0].cleared == 7u);
    OA_CHECK(g_apply.death_n == 0);

    wipe();
    prepare_live(hold.units[3]);
    hold.units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    hold.units[3].pos_x = 1;
    Body slot_zero;
    slot_zero.carrier = true;
    slot_zero.other = 0;
    apply_type(hold.units[3], 1, 16, false, slot_zero);
    OA_CHECK(static_cast<uint16_t>(hold.units[3].health) == 0x7777u);
    OA_CHECK(hold.units[3].pos_x == 1);
    OA_CHECK(g_apply.reparent_n == 0);

    wipe();
    prepare_live(hold.units[3]);
    hold.units[1].flags = 0;
    Body dead;
    dead.carrier = true;
    dead.other = 1;
    apply_type(hold.units[3], 1, 16, false, dead);
    OA_CHECK(static_cast<uint16_t>(hold.units[3].health) == 0x7777u);
    OA_CHECK(g_apply.reparent_n == 0);

    wipe();
    prepare_live(hold.units[3]);
    hold.env.unit_count = 7;
    hold.units[7].flags = OA_KINGDOMS_UNIT_ALIVE;
    Body past;
    past.carrier = true;
    past.other = 7;
    apply_type(hold.units[3], 1, 16, false, past);
    OA_CHECK(static_cast<uint16_t>(hold.units[3].health) == 0x7777u);

    wipe();
    prepare_live(hold.units[3]);
    hold.units[7].flags = OA_KINGDOMS_UNIT_ALIVE;
    Body last;
    last.carrier = true;
    last.other = 7;
    apply_type(hold.units[3], 1, 16, false, last);
    OA_CHECK(static_cast<uint16_t>(hold.units[3].health) == 0x9234u);
    OA_CHECK(g_apply.reparent_n == 1);
    OA_CHECK(g_apply.reparent_flag == 1u);
    OA_CHECK(g_apply.saved_link.slot == 7u);
    OA_CHECK(g_apply.saved_link.other == 7u);
    OA_CHECK(g_apply.saved_link.piece == static_cast<int8_t>(0x85));
    OA_CHECK(g_apply.saved_link.occupy == 3u);

    wipe();
    prepare_live(hold.units[3]);
    hold.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    hold.units[3].carrier = unit_ref_base + 1;
    hold.units[3].attach_piece = static_cast<int8_t>(0x85);
    Body same;
    same.carrier = true;
    same.other = 1;
    apply_type(hold.units[3], 1, 16, false, same);
    OA_CHECK(g_apply.reparent_n == 0);
    OA_CHECK(static_cast<uint16_t>(hold.units[3].health) == 0x9234u);

    wipe();
    prepare_live(hold.units[3]);
    hold.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    hold.units[3].carrier = unit_ref_base + 1;
    hold.units[3].attach_piece = 1;
    Body differ;
    differ.carrier = true;
    differ.other = 1;
    apply_type(hold.units[3], 1, 16, false, differ);
    OA_CHECK(g_apply.reparent_n == 1);
    OA_CHECK(g_apply.saved_link.other == 1u);
    OA_CHECK(g_apply.saved_link.piece == static_cast<int8_t>(0x85));

    // The carrier word names another live unit: the link is sent again.
    wipe();
    prepare_live(hold.units[3]);
    hold.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    hold.units[5].flags = OA_KINGDOMS_UNIT_ALIVE;
    hold.units[3].carrier = unit_ref_base + 5;
    hold.units[3].attach_piece = static_cast<int8_t>(0x85);
    Body other;
    other.carrier = true;
    other.other = 1;
    apply_type(hold.units[3], 1, 16, false, other);
    OA_CHECK(g_apply.reparent_n == 1);
    OA_CHECK(g_apply.saved_link.other == 1u);

    wipe();
    prepare_live(hold.units[3]);
    hold.units[3].carrier = unit_ref_base + 4;
    apply_type(hold.units[3], 1, 16, false, Body{});
    OA_CHECK(g_apply.reparent_n == 1);
    OA_CHECK(g_apply.saved_link.other == 0u);
    OA_CHECK(g_apply.saved_link.piece == static_cast<int8_t>(0xff));
    OA_CHECK(g_apply.saved_link.slot == 7u);
    OA_CHECK(g_apply.reparent_flag == 1u);
}

// Reference cases, generated: set rxtwyhtjkg, 2 cases. Do not edit by hand.
enum MovingBuffer : int8_t {
    moving_game,
    moving_unit,
    moving_motion,
    moving_script,
    moving_defs,
    moving_cursor,
    moving_words
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MovingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MovingCase {
    MovingRef stream{};
    MovingRef target{};
    uint32_t game_width{};
    MovingRef game_types{};
    uint16_t unit_type{};
    uint16_t unit_slot{};
    uint32_t unit_flags{};
    MovingRef unit_script{};
    MovingRef unit_motion{};
    uint8_t unit_seat{};
    uint16_t motion_flags{};
    uint32_t script_word{};
    MovingRef cursor_data{};
    uint32_t words_data[9]{};
    MovingRef match_ref{};
    uint32_t level_bits{};
    bool level_bits_written{};
    uint32_t level_bits_after{};
    /// Index into moving_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into moving_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MovingCase moving_cases[] = {
    {{moving_cursor, 0},
     {moving_unit, 0},
     16u,
     {moving_defs, 0},
     1u,
     2u,
     16777219u,
     {moving_script, 0},
     {moving_motion, 0},
     2u,
     6145u,
     7u,
     {moving_words, 0},
     {22413313u,
      2359706u,
      1180712992u,
      599787811u,
      2147483649u,
      572662306u,
      858993459u,
      1145324612u,
      0u},
     {moving_game, 0},
     4u,
     false,
     0,
     0,
     23,
     0,
     4},
    {{moving_cursor, 0},
     {moving_unit, 0},
     16u,
     {moving_defs, 0},
     1u,
     2u,
     16777219u,
     {moving_script, 0},
     {moving_motion, 0},
     2u,
     6145u,
     7u,
     {moving_words, 0},
     {22413314u,
      2359706u,
      1180712992u,
      599787811u,
      2147483649u,
      572662306u,
      858993459u,
      1145324612u,
      3u},
     {moving_game, 0},
     4u,
     false,
     0,
     23,
     2,
     4,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MovingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MovingChange moving_changes[] = {
    {moving_unit, 125, 0x30},  {moving_unit, 127, 0x10},  {moving_unit, 129, 0x20},
    {moving_unit, 268, 0x34},  {moving_unit, 269, 0x92},  {moving_motion, 8, 0x22},
    {moving_motion, 9, 0x22},  {moving_motion, 10, 0x22}, {moving_motion, 11, 0x22},
    {moving_motion, 12, 0x33}, {moving_motion, 13, 0x33}, {moving_motion, 14, 0x33},
    {moving_motion, 15, 0x33}, {moving_motion, 16, 0x44}, {moving_motion, 17, 0x44},
    {moving_motion, 18, 0x44}, {moving_motion, 19, 0x44}, {moving_motion, 32, 0x01},
    {moving_motion, 35, 0x80}, {moving_motion, 55, 0x00}, {moving_script, 4, 0x00},
    {moving_cursor, 4, 0x08},  {moving_cursor, 8, 0x02},  {moving_cursor, 4, 0x02},
    {moving_cursor, 8, 0x1c},
};

enum MovingCalled : uint8_t {
    moving_calls_place,
    moving_calls_activity,
    moving_calls_veteran,
    moving_calls_spawn
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MovingCall {
    MovingCalled called{};
    uint8_t argument_count{};
    MovingRef arguments[5]{};
    MovingRef result{};
};

inline constexpr MovingCall moving_calls[] = {
    {moving_calls_place,
     5,
     {{moving_unit, 0}, {-1, 11206656}, {-1, 13434880}, {-1, 1179648}, {-1, 3}},
     {-1, 0}},
    {moving_calls_activity, 3, {{moving_unit, 0}, {-1, 60}, {-1, 1}}, {-1, 0}},
    {moving_calls_activity, 3, {{moving_unit, 0}, {-1, 195}, {-1, 0}}, {-1, 0}},
    {moving_calls_veteran, 2, {{moving_unit, 0}, {-1, 2}}, {-1, 0}},
    {moving_calls_spawn, 2, {{-1, 2}, {-2, 0}}, {-1, 0}},
};
// End of reference cases rxtwyhtjkg.

void check_moving_state() {
    for (const auto& c : moving_cases) {
        wipe();
        hold.game.type_id_bits = c.game_width;
        auto& target = hold.units[3];
        prepare_live(target);
        target.type_index = c.unit_type;
        target.slot_index = c.unit_slot;
        target.flags = c.unit_flags;
        target.seat_byte = c.unit_seat;
        target.motion = 1;
        target.health = 0;
        target.build_remaining = 0;
        hold.motion.flags = c.motion_flags;
        hold.scripts[3].cleared = c.script_word;
        BitCursor stream{c.words_data, 0, 0};
        sim_apply_full_unit_state(hold.env, stream, target, c.level_bits, {}, {}, apply_hooks());
        int word = 0;
        int bit = 0;
        auto expected_motion = decltype(hold.motion){};
        expected_motion.flags = c.motion_flags;
        for (unsigned i = 0; i < c.change_count; ++i) {
            const auto& change = moving_changes[c.first_change + i];
            switch (change.buffer) {
            case moving_cursor:
                OA_CHECK(change.offset == 4 || change.offset == 8);
                (change.offset == 4 ? word : bit) = change.value;
                break;
            case moving_script:
                OA_CHECK(change.offset == 4 && hold.scripts[3].cleared == change.value);
                break;
            case moving_motion:
                OA_CHECK(change.offset < sizeof expected_motion);
                reinterpret_cast<unsigned char*>(&expected_motion)[change.offset] = change.value;
                break;
            case moving_unit:
                OA_CHECK(change.offset < sizeof target);
                OA_CHECK(
                    reinterpret_cast<const unsigned char*>(&target)[change.offset] == change.value
                );
                break;
            default:
                OA_CHECK(false);
            }
        }
        OA_CHECK(stream.word_index == word && stream.bit_index == bit);
        OA_CHECK(std::memcmp(&hold.motion, &expected_motion, sizeof expected_motion) == 0);
        const auto* calls = moving_calls + c.first_call;
        if (calls[0].called == moving_calls_spawn) {
            OA_CHECK(c.call_count == 1 && calls[0].arguments[0].offset == target.seat_byte);
            OA_CHECK(session::spawn_message_kind == 6);
            OA_CHECK(target.health == 0 && hold.scripts[3].cleared == 7);
        } else {
            OA_CHECK(c.call_count == 4 && calls[0].called == moving_calls_place);
            OA_CHECK(target.pos_x == calls[0].arguments[1].offset);
            OA_CHECK(target.pos_y == calls[0].arguments[2].offset);
            OA_CHECK(target.pos_z == calls[0].arguments[3].offset);
            OA_CHECK(word_bit(target.flags, 3) == calls[0].arguments[4].offset);
            OA_CHECK(
                calls[1].called == moving_calls_activity && calls[2].called == moving_calls_activity
            );
            OA_CHECK(session::activity_or_mode == calls[1].arguments[2].offset);
            OA_CHECK(session::activity_and_mode == calls[2].arguments[2].offset);
            OA_CHECK(target.activity == calls[1].arguments[1].offset);
            OA_CHECK(static_cast<uint8_t>(~target.activity) == calls[2].arguments[1].offset);
            OA_CHECK(calls[3].called == moving_calls_veteran && calls[3].arguments[1].offset == 2);
            OA_CHECK(target.experience == 5);
        }
    }
}

void check_motion_and_wrap() {
    wipe();
    prepare_live(hold.units[3]);
    hold.units[3].motion = 1;
    hold.motion.flags = 0x0001u;
    Body moving;
    moving.motion = true;
    apply_type(hold.units[3], 1, 16, false, moving);
    OA_CHECK(hold.motion.speed == static_cast<int32_t>(0x80000001u));
    OA_CHECK(hold.motion.along == static_cast<int32_t>(0x22222222u));
    OA_CHECK(hold.motion.cross == static_cast<int32_t>(0x33333333u));
    OA_CHECK(hold.motion.lateral == static_cast<int32_t>(0x44444444u));
    OA_CHECK(hold.motion.flags == 0x1801u);
    OA_CHECK(g_apply.reads == 16);
    OA_CHECK(g_apply.motion_n == 1);

    wipe();
    prepare_live(hold.units[3]);
    hold.units[3].motion = 0;
    apply_type(hold.units[3], 1, 16, false, Body{});
    OA_CHECK(g_apply.reads == 12);
    OA_CHECK(g_apply.motion_n == 0);

    wipe();
    prepare_live(hold.units[3]);
    hold.game.type_id_bits = 31;
    apply_type(hold.units[3], 1, 31, false, Body{});
    OA_CHECK(hold.units[3].pos_x == static_cast<int32_t>(0x00ab0000));
    OA_CHECK(hold.units[3].heading == 0x1000u);
    OA_CHECK(word_bit(hold.units[3].flags, 0x4000u) != 0u);
}

struct ShutdownTrace {
    Log<24> log;
    uint32_t desktop_value = 0x11u;
    uint32_t child = 0x22u;
    uint32_t closed = 0;
    uint32_t dismissed = 0;
    uint32_t dismiss_code = 0;
    oa::kingdoms::KingdomsMessage* messages = nullptr;
    uint32_t settings = 0;
    uint32_t freed[4]{};
    int free_n = 0;
    int lock_n = 0;
};

ShutdownTrace g_shut;

uint32_t shut_desktop(void*) {
    g_shut.log.add("desktop");
    return g_shut.desktop_value;
}

uint32_t shut_close(void*, uint32_t desktop) {
    g_shut.log.add("close_desktop");
    g_shut.closed = desktop;
    return g_shut.child;
}

void shut_present(void*) {
    g_shut.log.add("release_present");
}

void shut_dismiss(void*, uint32_t child, uint32_t code) {
    g_shut.log.add("dismiss");
    g_shut.dismissed = child;
    g_shut.dismiss_code = code;
}

void shut_palette(void*) {
    g_shut.log.add("release_palette");
}

void shut_sound(void*) {
    g_shut.log.add("release_sound");
}

void shut_map(void*) {
    g_shut.log.add("release_map");
}

void* shut_lock(void*) {
    if (g_shut.log.times("release_loaded_maps") == 0)
        g_shut.log.add("release_loaded_maps");
    g_shut.lock_n += 1;
    return &g_shut;
}

void* shut_open(void*, void*) {
    return &g_shut;
}

void shut_unlock(void*, void*) {
}

void shut_slot(void*, void*, void*, int32_t) {
}

void shut_labels(void*) {
    g_shut.log.add("clear_labels");
}

void shut_cursor(void*) {
    g_shut.log.add("release_cursor");
}

void shut_fog(void*) {
    g_shut.log.add("release_fog");
}

void shut_messages(void*, oa::kingdoms::KingdomsMessage* first) {
    g_shut.log.add("release_messages");
    g_shut.messages = first;
}

void shut_mission_files(void*) {
    g_shut.log.add("release_mission_files");
}

void shut_units(void*) {
    g_shut.log.add("release_units");
}

void shut_files(void*) {
    g_shut.log.add("release_files");
}

void shut_settings(void*, uint32_t settings) {
    g_shut.log.add("release_settings");
    g_shut.settings = settings;
}

void shut_free(void*, uint32_t object) {
    g_shut.log.add("free_object");
    if (g_shut.free_n < 4)
        g_shut.freed[g_shut.free_n] = object;
    g_shut.free_n += 1;
}

ShutdownHooks shutdown_hooks() {
    ShutdownHooks hooks{};
    hooks.desktop = shut_desktop;
    hooks.close_desktop = shut_close;
    hooks.release_present = shut_present;
    hooks.dismiss = shut_dismiss;
    hooks.release_palette = shut_palette;
    hooks.release_sound = shut_sound;
    hooks.release_map = shut_map;
    hooks.clear_labels = shut_labels;
    hooks.release_cursor = shut_cursor;
    hooks.release_fog = shut_fog;
    hooks.release_messages = shut_messages;
    hooks.release_mission_files = shut_mission_files;
    hooks.release_units = shut_units;
    hooks.release_files = shut_files;
    hooks.release_settings = shut_settings;
    hooks.free_object = shut_free;
    return hooks;
}

oa::kingdoms::sim::map::LoadedMapHooks map_hooks() {
    oa::kingdoms::sim::map::LoadedMapHooks hooks{};
    hooks.lock_surfaces = shut_lock;
    hooks.open_surface = shut_open;
    hooks.unlock_surfaces = shut_unlock;
    hooks.release_slot = shut_slot;
    return hooks;
}

// Reference cases, generated: set txmjtjqhsh, 1 case. Do not edit by hand.
enum ShutdownBuffer : int8_t { shutdown_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShutdownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShutdownCase {
    uint32_t game_input{};
    ShutdownRef match_ref{};
    uint32_t settings{};
    bool settings_written{};
    uint32_t settings_after{};
    /// Index into shutdown_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShutdownCase shutdown_cases[] = {
    {102u, {shutdown_game, 0}, 85u, false, 0, 0, 17},
};

enum ShutdownCalled : uint8_t {
    shutdown_calls_desktop,
    shutdown_calls_close_desktop,
    shutdown_calls_release_present,
    shutdown_calls_release_palette,
    shutdown_calls_release_sound,
    shutdown_calls_release_map,
    shutdown_calls_release_loaded_maps,
    shutdown_calls_clear_labels,
    shutdown_calls_release_cursor,
    shutdown_calls_release_fog,
    shutdown_calls_release_messages,
    shutdown_calls_release_mission_files,
    shutdown_calls_release_units,
    shutdown_calls_release_files,
    shutdown_calls_release_settings,
    shutdown_calls_free_object
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShutdownCall {
    ShutdownCalled called{};
    uint8_t argument_count{};
    ShutdownRef arguments[1]{};
    ShutdownRef result{};
};

inline constexpr ShutdownCall shutdown_calls[] = {
    {shutdown_calls_desktop, 0, {}, {-1, 17}},
    {shutdown_calls_close_desktop, 1, {{-1, 17}}, {-1, 0}},
    {shutdown_calls_release_present, 0, {}, {-1, 0}},
    {shutdown_calls_release_palette, 0, {}, {-1, 0}},
    {shutdown_calls_release_sound, 0, {}, {-1, 0}},
    {shutdown_calls_release_map, 0, {}, {-1, 0}},
    {shutdown_calls_release_loaded_maps, 0, {}, {-1, 0}},
    {shutdown_calls_clear_labels, 0, {}, {-1, 0}},
    {shutdown_calls_release_cursor, 0, {}, {-1, 0}},
    {shutdown_calls_release_fog, 0, {}, {-1, 0}},
    {shutdown_calls_release_messages, 1, {{shutdown_game, 36}}, {-1, 0}},
    {shutdown_calls_release_mission_files, 0, {}, {-1, 0}},
    {shutdown_calls_release_units, 0, {}, {-1, 0}},
    {shutdown_calls_release_files, 0, {}, {-1, 0}},
    {shutdown_calls_release_settings, 1, {{-1, 85}}, {-1, 0}},
    {shutdown_calls_free_object, 1, {{-1, 85}}, {-1, 0}},
    {shutdown_calls_free_object, 1, {{-1, 102}}, {-1, 0}},
};
// End of reference cases txmjtjqhsh.

void check_shutdown() {
    for (const auto& c : shutdown_cases) {
        wipe();
        g_shut = {};
        g_shut.desktop_value = static_cast<uint32_t>(shutdown_calls[c.first_call].result.offset);
        g_shut.child = static_cast<uint32_t>(shutdown_calls[c.first_call + 1].result.offset);
        hold.game.input_block = c.game_input;
        oa::kingdoms::sim::map::LoadedPictures maps{};
        sim_shutdown_match(hold.game, c.settings, maps, map_hooks(), shutdown_hooks());
        const char* names[] = {
            "desktop",
            "close_desktop",
            "release_present",
            "release_palette",
            "release_sound",
            "release_map",
            "release_loaded_maps",
            "clear_labels",
            "release_cursor",
            "release_fog",
            "release_messages",
            "release_mission_files",
            "release_units",
            "release_files",
            "release_settings",
            "free_object"
        };
        OA_CHECK(static_cast<unsigned>(g_shut.log.count) == c.call_count);
        int freed = 0;
        for (unsigned i = 0; i < c.call_count && i < static_cast<unsigned>(g_shut.log.count); ++i) {
            const auto& call = shutdown_calls[c.first_call + i];
            OA_CHECK(std::strcmp(g_shut.log.names[i], names[call.called]) == 0);
            const auto arg = call.arguments[0].offset;
            if (call.called == shutdown_calls_close_desktop)
                OA_CHECK(g_shut.closed == arg);
            if (call.called == shutdown_calls_release_messages) {
                OA_CHECK(g_shut.messages == &hold.game.messages[0]);
                OA_CHECK(arg == offsetof(KingdomsGame, messages));
            }
            if (call.called == shutdown_calls_release_settings)
                OA_CHECK(g_shut.settings == arg);
            if (call.called == shutdown_calls_free_object)
                OA_CHECK(g_shut.freed[freed++] == arg);
        }
        OA_CHECK(freed == g_shut.free_n);
    }
    wipe();
    KingdomsGame& game = hold.game;
    game.input_block = 0x66u;
    g_shut = {};
    g_shut.child = 0x22u;
    oa::kingdoms::sim::map::LoadedPictures pictures{};
    sim_shutdown_match(game, 0x55u, pictures, map_hooks(), shutdown_hooks());
    const char* full[] = {
        "desktop",
        "close_desktop",
        "release_present",
        "dismiss",
        "release_palette",
        "release_sound",
        "release_map",
        "release_loaded_maps",
        "clear_labels",
        "release_cursor",
        "release_fog",
        "release_messages",
        "release_mission_files",
        "release_units",
        "release_files",
        "release_settings",
        "free_object",
        "free_object",
    };
    expect_log(g_shut.log, full, 18);
    OA_CHECK(g_shut.closed == 0x11u);
    OA_CHECK(g_shut.dismissed == 0x22u);
    OA_CHECK(g_shut.dismiss_code == 1u);
    OA_CHECK(g_shut.messages == &game.messages[0]);
    OA_CHECK(g_shut.settings == 0x55u);
    OA_CHECK(g_shut.free_n == 2);
    OA_CHECK(g_shut.freed[0] == 0x55u);
    OA_CHECK(g_shut.freed[1] == 0x66u);
    OA_CHECK(g_shut.lock_n == 2);

    g_shut = {};
    g_shut.child = 0;
    pictures = {};
    sim_shutdown_match(game, 0x55u, pictures, map_hooks(), shutdown_hooks());
    OA_CHECK(g_shut.log.times("dismiss") == 0);
    OA_CHECK(g_shut.log.times("release_settings") == 1);
    OA_CHECK(g_shut.freed[0] == 0x55u);

    g_shut = {};
    g_shut.child = 0x22u;
    pictures = {};
    sim_shutdown_match(game, 0, pictures, map_hooks(), shutdown_hooks());
    OA_CHECK(g_shut.log.times("release_settings") == 0);
    OA_CHECK(g_shut.free_n == 1);
    OA_CHECK(g_shut.freed[0] == 0x66u);
    OA_CHECK(g_shut.log.times("dismiss") == 1);
}

struct PhaseTrace {
    Log<8> log;
    KingdomsGame* game = nullptr;
    uint32_t kinds[4]{};
    int kind_n = 0;
    int kind_i = 0;
    int alliance_n = 0;
    int32_t phase = 0;
    int phase_n = 0;
};

PhaseTrace g_phase;

uint32_t phase_kind(void*, uint32_t) {
    g_phase.log.add("session_kind");
    if (g_phase.kind_i < g_phase.kind_n)
        return g_phase.kinds[g_phase.kind_i++];
    return 0;
}

void phase_rebuild(void*, uint32_t* object) {
    g_phase.log.add("alliance_rebuild");
    OA_CHECK(object != nullptr);
    ++g_phase.alliance_n;
}

void phase_store(void*, int32_t phase) {
    g_phase.log.add("set_phase");
    g_phase.phase = phase;
    g_phase.phase_n += 1;
    if (g_phase.game != nullptr)
        g_phase.game->match_phase = phase;
}

PhaseHooks phase_hooks() {
    PhaseHooks hooks{};
    hooks.session_kind = phase_kind;
    hooks.alliance_rebuild = phase_rebuild;
    hooks.set_phase = phase_store;
    return hooks;
}

// Reference cases, generated: set vnmpnnthhy, 2 cases. Do not edit by hand.
enum PhaseBuffer : int8_t { phase_game, phase_scenario };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PhaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PhaseCase {
    PhaseRef game_mission{};
    uint32_t scenario_kind{};
    PhaseRef match_ref{};
    /// Index into phase_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PhaseCase phase_cases[] = {
    {{phase_scenario, 0}, 1u, {phase_game, 0}, 0, 1},
    {{phase_scenario, 0}, 2u, {phase_game, 0}, 1, 4},
};

enum PhaseCalled : uint8_t {
    phase_calls_alliance_begin,
    phase_calls_alliance_rebuild,
    phase_calls_alliance_finish,
    phase_calls_set_phase
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PhaseCall {
    PhaseCalled called{};
    uint8_t argument_count{};
    PhaseRef arguments[2]{};
    PhaseRef result{};
};

inline constexpr PhaseCall phase_calls[] = {
    {phase_calls_set_phase, 1, {{-1, 3}}, {-1, 0}},
    {phase_calls_alliance_begin, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {phase_calls_alliance_rebuild, 1, {{-2, 0}}, {-1, 0}},
    {phase_calls_alliance_finish, 1, {{-2, 0}}, {-1, 0}},
    {phase_calls_set_phase, 1, {{-1, 3}}, {-1, 0}},
};
// End of reference cases vnmpnnthhy.

void check_phase() {
    for (const auto& c : phase_cases) {
        wipe();
        auto& game = hold.game;
        game.mission = 0x51u;
        game.match_phase = 77;
        g_phase = {};
        g_phase.kinds[0] = c.scenario_kind;
        g_phase.kind_n = 1;
        sim_set_match_phase_3(game, phase_hooks());
        OA_CHECK(game.match_phase == 77);
        OA_CHECK(g_phase.phase_n == 1);
        OA_CHECK(g_phase.phase == phase_calls[c.first_call + c.call_count - 1].arguments[0].offset);
        OA_CHECK(g_phase.alliance_n == (c.call_count == 4 ? 1 : 0));
        OA_CHECK(g_phase.log.count == 2 + g_phase.alliance_n);
        OA_CHECK(std::strcmp(g_phase.log.names[0], "session_kind") == 0);
        if (c.call_count == 4) {
            // A zero reset preserves both rows and the closing operation has no effect.
            OA_CHECK(phase_calls[c.first_call].arguments[1].offset == 0);
            OA_CHECK(std::strcmp(g_phase.log.names[1], "alliance_rebuild") == 0);
        }
        OA_CHECK(std::strcmp(g_phase.log.names[g_phase.log.count - 1], "set_phase") == 0);
    }
}

struct PumpTrace {
    Log<40> log;
    tick::MatchClock match{};
    tick::InputHold input{};
    tick::TickRecords records{};
    tick::TickHooks ticks{};
    oa::kingdoms::sim::core::commands::GameSpeed speed{};
    uint32_t seed{};
    double seconds = 0;
    uint32_t mapped = 0;
    uint32_t kinds[6]{};
    int kind_n = 0;
    int kind_i = 0;
    uint32_t end_block = 0;
    int end_n = 0;
    uint32_t drop_block = 0;
    int drop_open_n = 0;
    uint32_t flag_value = 0xffffffffu;
    uint32_t host = 0;
    int32_t drops = 0;
    int drop_n = 0;
    int32_t pending = 0;
    uint32_t seat = 0;
    uint32_t seat_args[12]{};
    int seat_n = 0;
    uint32_t reject_ids[12]{};
    uint32_t reject_reasons[12]{};
    int reject_n = 0;
    uint32_t notify_a = 0;
    uint32_t notify_b = 0;
    int notify_n = 0;
    int mark_n = 0;
    int cycles = 0;
    int32_t phase = 0;
    int phase_n = 0;
    uint32_t saved = 11;
    uint32_t word = 22;
    uint32_t applied = 0;
    uint32_t restored = 0;
    int saved_n = 0;
    char copied[256]{};
    int copied_len = 0;
    int reload_n = 0;
    int after_n = 0;
    int leave_n = 0;
    int debug_n = 0;
    int file_n = 0;
    int clock_n = 0;
    int prepare_n = 0;
    char debug[512]{};
    char file_text[512]{};
    KingdomsGame* game = nullptr;
    bool rewrite_players = false;
    uint16_t rewritten = 0;
    const char* name_text = nullptr;
};

PumpTrace g_pump;

void clear_pump(KingdomsGame& game) {
    g_pump = {};
    g_pump.game = &game;
    game.phase_timer.sampling = 1;
    game.phase_timer.sample_lo = 0;
    game.phase_timer.accum[21] = {};
    g_pump.match.command_line = "";
    g_pump.match.runtime_seed = &g_pump.seed;
    g_pump.input.quiet = 1;
    g_pump.ticks.milliseconds = [](void*) -> int32_t {
        g_pump.log.add("step");
        return 0;
    };
    g_pump.ticks.list_units = [](void*) {};
    g_pump.ticks.refresh_desktop = [](void*, int32_t, int32_t) {};
    g_pump.ticks.init_seat = [](void*, int32_t seat, int32_t, int32_t, int32_t) {
        OA_CHECK(seat == g_pump.after_n);
        ++g_pump.after_n;
    };
    g_pump.ticks.phase.read_cycles = [](void*) -> uint64_t {
        // The quiet frame step itself has an opening and a closing sample.
        ++g_pump.cycles;
        if (g_pump.cycles == 1 || g_pump.clock_n != 0) {
            g_pump.log.add("mark");
            ++g_pump.mark_n;
        }
        return static_cast<uint64_t>(g_pump.cycles);
    };
}

FrameStep frame_step() {
    return {g_pump.match, g_pump.speed, g_pump.input, g_pump.records, g_pump.ticks};
}

double pump_seconds(void*) {
    g_pump.log.add("frame_seconds");
    g_pump.clock_n += 1;
    return g_pump.seconds;
}

uint32_t pump_mapped(void*) {
    return g_pump.mapped;
}

void pump_debug(void*, const char* text) {
    g_pump.debug_n += 1;
    std::snprintf(g_pump.debug, sizeof g_pump.debug, "%s", text);
}

void pump_file(void*, const char* text) {
    g_pump.file_n += 1;
    std::snprintf(g_pump.file_text, sizeof g_pump.file_text, "%s", text);
}

uint32_t pump_kind(void*, uint32_t) {
    g_pump.log.add("kind");
    if (g_pump.kind_i < g_pump.kind_n)
        return g_pump.kinds[g_pump.kind_i++];
    if (g_pump.kind_n > 0)
        return g_pump.kinds[g_pump.kind_n - 1];
    return 0;
}

void pump_leave(void*) {
    g_pump.log.add("leave");
    g_pump.leave_n += 1;
    if (g_pump.rewrite_players)
        g_pump.game->player_count = g_pump.rewritten;
}

uint32_t pump_end(void*) {
    g_pump.log.add("open_end");
    g_pump.end_n += 1;
    return g_pump.end_block;
}

uint32_t pump_host(void*) {
    g_pump.log.add("host");
    return g_pump.host;
}

void pump_prepare(void*) {
    g_pump.log.add("prepare");
    g_pump.prepare_n += 1;
}

int32_t pump_drops(void*) {
    g_pump.log.add("drops");
    g_pump.drop_n += 1;
    return g_pump.drops;
}

int32_t pump_pending(void*) {
    g_pump.log.add("pending");
    return g_pump.pending;
}

uint32_t pump_drop_seat(void*) {
    g_pump.log.add("drop_seat");
    return g_pump.seat;
}

uint32_t pump_open_drop(void*, uint32_t flag) {
    g_pump.log.add("open_drop");
    g_pump.drop_open_n += 1;
    g_pump.flag_value = flag;
    return g_pump.drop_block;
}

uint32_t pump_seat_id(void*, uint32_t seat) {
    g_pump.log.add("seat");
    if (g_pump.seat_n < 12)
        g_pump.seat_args[g_pump.seat_n] = seat;
    g_pump.seat_n += 1;
    return 0x40u + seat;
}

void pump_reject(void*, uint32_t id, uint32_t reason) {
    g_pump.log.add("reject");
    if (g_pump.reject_n < 12) {
        g_pump.reject_ids[g_pump.reject_n] = id;
        g_pump.reject_reasons[g_pump.reject_n] = reason;
    }
    g_pump.reject_n += 1;
}

void pump_notify(void*, uint32_t first, uint32_t second) {
    g_pump.log.add("notify");
    g_pump.notify_a = first;
    g_pump.notify_b = second;
    g_pump.notify_n += 1;
}

uint32_t pump_saved(void*, uint32_t) {
    g_pump.saved_n += 1;
    return g_pump.saved;
}

uint32_t pump_word(void*, uint32_t) {
    return g_pump.word;
}

void pump_apply(void*, uint32_t, uint32_t word) {
    g_pump.applied = word;
}

void pump_restore(void*, uint32_t, uint32_t saved) {
    g_pump.restored = saved;
}

const char* pump_name(void*, uint32_t) {
    return g_pump.name_text;
}

void pump_reload(void*, uint32_t, const char* name) {
    g_pump.reload_n += 1;
    int length = 0;
    while (length < 255 && name[length] != '\0')
        ++length;
    std::memcpy(g_pump.copied, name, static_cast<std::size_t>(length) + 1u);
    g_pump.copied_len = length;
}

void pump_render(void*) {
    g_pump.log.add("render");
}

void pump_set_phase(void*, int32_t phase) {
    g_pump.phase = phase;
    g_pump.phase_n += 1;
    g_pump.game->match_phase = phase;
}

PumpHooks pump_hooks() {
    PumpHooks hooks{};
    hooks.render_view = pump_render;
    hooks.frame_seconds = pump_seconds;
    hooks.mapped_bytes = pump_mapped;
    hooks.debug_line = pump_debug;
    hooks.write_timing_file = pump_file;
    hooks.session_kind = pump_kind;
    hooks.leave_match = pump_leave;
    hooks.open_end_match = pump_end;
    hooks.host_still_connected = pump_host;
    hooks.prepare_drop = pump_prepare;
    hooks.drop_count = pump_drops;
    hooks.pending_drop = pump_pending;
    hooks.drop_seat = pump_drop_seat;
    hooks.open_drop = pump_open_drop;
    hooks.seat_id = pump_seat_id;
    hooks.reject_seat = pump_reject;
    hooks.notify_drop = pump_notify;
    hooks.mission_saved = pump_saved;
    hooks.mission_word = pump_word;
    hooks.mission_apply = pump_apply;
    hooks.mission_restore = pump_restore;
    hooks.mission_name = pump_name;
    hooks.reload_named = pump_reload;
    hooks.set_phase = pump_set_phase;
    return hooks;
}

void check_timing() {
    wipe();
    KingdomsGame& game = hold.game;
    clear_pump(game);
    FrameClock clock{};
    clock.frames = 41;
    clock.started_at = 0;
    g_pump.match.command_line = "-AutoStop=1";
    g_pump.seconds = 3.0;
    g_pump.mapped = 2048;
    g_pump.kinds[0] = 4;
    g_pump.kind_n = 1;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(clock.frames == 42u);
    OA_CHECK(g_pump.clock_n == 1);
    OA_CHECK(g_pump.debug_n == 1);
    OA_CHECK(g_pump.file_n == 1);
    OA_CHECK(std::strcmp(g_pump.debug, g_pump.file_text) == 0);
    OA_CHECK(std::strstr(g_pump.debug, "42 frames in 3.000000 seconds for new TAK.") != nullptr);
    OA_CHECK(std::strstr(g_pump.debug, "2K mapped in.") != nullptr);
    OA_CHECK(std::strstr(g_pump.debug, "Time: ") == g_pump.debug);
    OA_CHECK(std::strstr(g_pump.debug, " 00 ") == nullptr);
    OA_CHECK(word_bit(game.link_flags, 0x0002u) != 0u);
    OA_CHECK(g_pump.leave_n == 1);
    OA_CHECK(g_pump.end_n == 1);
    OA_CHECK(g_pump.mark_n == 0);

    clear_pump(game);
    game.link_flags = 0;
    clock.frames = 4;
    g_pump.seconds = 3.0;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(clock.frames == 5u);
    OA_CHECK(g_pump.clock_n == 1);
    OA_CHECK(g_pump.match.autostop_seen == 1);
    OA_CHECK(g_pump.debug_n == 0);
    OA_CHECK(game.link_flags == 0u);
    OA_CHECK(g_pump.leave_n == 0);

    clear_pump(game);
    clock.frames = 4;
    clock.started_at = 0;
    g_pump.match.command_line = "-AutoStop=100";
    g_pump.seconds = 3.0;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.debug_n == 0);
    OA_CHECK(game.link_flags == 0u);

    clear_pump(game);
    clock.started_at = 0;
    g_pump.match.command_line = "-AutoStop=3";
    g_pump.seconds = 3.0;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.debug_n == 0);
    OA_CHECK(word_bit(game.link_flags, 0x0002u) == 0u);

    clear_pump(game);
    clock.frames = 9;
    clock.started_at = 1.25;
    g_pump.match.command_line = "-AutoStop=1";
    g_pump.seconds = 4.25;
    g_pump.mapped = 2048;
    g_pump.kinds[0] = 4;
    g_pump.kind_n = 1;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(std::strstr(g_pump.debug, "10 frames in 3.000000 seconds") != nullptr);

    clear_pump(game);
    clock.started_at = 0;
    g_pump.match.command_line = "-AutoStop=1";
    g_pump.seconds = std::bit_cast<double>(0x7ff8000000000000ull);
    g_pump.mapped = 2048;
    g_pump.kinds[0] = 4;
    g_pump.kind_n = 1;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.debug_n == 1);
    OA_CHECK(word_bit(game.link_flags, 0x0002u) != 0u);
}

// Reference cases, generated: set xyhkjnkphn, 7 cases. Do not edit by hand.
enum PumpBuffer : int8_t { pump_game, pump_block, pump_scenario, pump_other_info };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PumpRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PumpCase {
    uint32_t game_marks{};
    uint16_t game_flags{};
    PumpRef game_local_info{};
    PumpRef game_mission{};
    uint32_t game_last_taken{};
    uint8_t game_last_status{};
    uint8_t game_last_index{};
    PumpRef game_other{};
    uint8_t other_info_flags{};
    PumpRef match_ref{};
    uint32_t frames{};
    bool frames_written{};
    uint32_t frames_after{};
    /// Index into pump_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pump_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PumpCase pump_cases[] = {
    {1u,
     0u,
     {pump_block, 0},
     {pump_scenario, 0},
     0u,
     0u,
     0u,
     {pump_other_info, 0},
     1u,
     {pump_game, 0},
     41u,
     true,
     42u,
     0,
     0,
     0,
     6},
    {1u,
     2u,
     {pump_block, 0},
     {pump_scenario, 0},
     0u,
     0u,
     0u,
     {pump_other_info, 0},
     1u,
     {pump_game, 0},
     41u,
     true,
     42u,
     0,
     0,
     6,
     8},
    {1u,
     18u,
     {pump_block, 0},
     {pump_scenario, 0},
     0u,
     0u,
     0u,
     {pump_other_info, 0},
     1u,
     {pump_game, 0},
     41u,
     true,
     42u,
     0,
     0,
     14,
     11},
    {1u,
     18u,
     {pump_block, 0},
     {pump_scenario, 0},
     0u,
     0u,
     0u,
     {pump_other_info, 0},
     1u,
     {pump_game, 0},
     41u,
     true,
     42u,
     0,
     0,
     25,
     10},
    {1u,
     2u,
     {pump_block, 0},
     {pump_scenario, 0},
     1u,
     2u,
     8u,
     {pump_other_info, 0},
     1u,
     {pump_game, 0},
     41u,
     true,
     42u,
     0,
     2,
     35,
     11},
    {1u,
     18u,
     {pump_block, 0},
     {pump_scenario, 0},
     1u,
     2u,
     8u,
     {pump_other_info, 0},
     1u,
     {pump_game, 0},
     41u,
     true,
     42u,
     2,
     0,
     46,
     13},
    {1u,
     2u,
     {pump_block, 0},
     {pump_scenario, 0},
     1u,
     2u,
     8u,
     {pump_other_info, 0},
     1u,
     {pump_game, 0},
     41u,
     true,
     42u,
     2,
     2,
     59,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PumpChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PumpChange pump_changes[] = {
    {pump_game, 106388, 0x12},
    {pump_block, 155, 0x01},
    {pump_game, 106388, 0x12},
    {pump_block, 155, 0x01},
};

enum PumpCalled : uint8_t {
    pump_calls_render,
    pump_calls_mark,
    pump_calls_step,
    pump_calls_seconds,
    pump_calls_stop,
    pump_calls_kind,
    pump_calls_leave,
    pump_calls_open_end,
    pump_calls_host,
    pump_calls_notify,
    pump_calls_prepare,
    pump_calls_count,
    pump_calls_pending,
    pump_calls_seat,
    pump_calls_reject,
    pump_calls_drop_seat
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PumpCall {
    PumpCalled called{};
    uint8_t argument_count{};
    PumpRef arguments[2]{};
    PumpRef result{};
};

inline constexpr PumpCall pump_calls[] = {
    {pump_calls_render, 0, {}, {-1, 0}},
    {pump_calls_mark, 2, {{pump_game, 97824}, {-1, 21}}, {-1, 0}},
    {pump_calls_step, 0, {}, {-1, 0}},
    {pump_calls_seconds, 0, {}, {-1, 0}},
    {pump_calls_stop, 0, {}, {-1, 0}},
    {pump_calls_mark, 2, {{pump_game, 97824}, {-1, 21}}, {-1, 0}},
    {pump_calls_render, 0, {}, {-1, 0}},
    {pump_calls_mark, 2, {{pump_game, 97824}, {-1, 21}}, {-1, 0}},
    {pump_calls_step, 0, {}, {-1, 0}},
    {pump_calls_seconds, 0, {}, {-1, 0}},
    {pump_calls_stop, 0, {}, {-1, 0}},
    {pump_calls_kind, 1, {{pump_scenario, 0}}, {-1, 4}},
    {pump_calls_leave, 0, {}, {-1, 0}},
    {pump_calls_open_end, 1, {{-1, 159}}, {-1, 0}},
    {pump_calls_render, 0, {}, {-1, 0}},
    {pump_calls_mark, 2, {{pump_game, 97824}, {-1, 21}}, {-1, 0}},
    {pump_calls_step, 0, {}, {-1, 0}},
    {pump_calls_seconds, 0, {}, {-1, 0}},
    {pump_calls_stop, 0, {}, {-1, 0}},
    {pump_calls_kind, 1, {{pump_scenario, 0}}, {-1, 3}},
    {pump_calls_host, 0, {}, {-1, 1}},
    {pump_calls_kind, 1, {{pump_scenario, 0}}, {-1, 3}},
    {pump_calls_notify, 2, {{-1, 7}, {-1, 3}}, {-1, 0}},
    {pump_calls_leave, 0, {}, {-1, 0}},
    {pump_calls_open_end, 1, {{-1, 159}}, {-1, 0}},
    {pump_calls_render, 0, {}, {-1, 0}},
    {pump_calls_mark, 2, {{pump_game, 97824}, {-1, 21}}, {-1, 0}},
    {pump_calls_step, 0, {}, {-1, 0}},
    {pump_calls_seconds, 0, {}, {-1, 0}},
    {pump_calls_stop, 0, {}, {-1, 0}},
    {pump_calls_kind, 1, {{pump_scenario, 0}}, {-1, 3}},
    {pump_calls_host, 0, {}, {-1, 1}},
    {pump_calls_kind, 1, {{pump_scenario, 0}}, {-1, 4}},
    {pump_calls_leave, 0, {}, {-1, 0}},
    {pump_calls_open_end, 1, {{-1, 159}}, {-1, 0}},
    {pump_calls_render, 0, {}, {-1, 0}},
    {pump_calls_mark, 2, {{pump_game, 97824}, {-1, 21}}, {-1, 0}},
    {pump_calls_step, 0, {}, {-1, 0}},
    {pump_calls_seconds, 0, {}, {-1, 0}},
    {pump_calls_stop, 0, {}, {-1, 0}},
    {pump_calls_kind, 1, {{pump_scenario, 0}}, {-1, 3}},
    {pump_calls_host, 0, {}, {-1, 1}},
    {pump_calls_prepare, 0, {}, {-1, 0}},
    {pump_calls_count, 0, {}, {-1, 1}},
    {pump_calls_pending, 0, {}, {-1, 1}},
    {pump_calls_open_end, 1, {{-1, 171}}, {-1, 0}},
    {pump_calls_render, 0, {}, {-1, 0}},
    {pump_calls_mark, 2, {{pump_game, 97824}, {-1, 21}}, {-1, 0}},
    {pump_calls_step, 0, {}, {-1, 0}},
    {pump_calls_seconds, 0, {}, {-1, 0}},
    {pump_calls_stop, 0, {}, {-1, 0}},
    {pump_calls_kind, 1, {{pump_scenario, 0}}, {-1, 3}},
    {pump_calls_host, 0, {}, {-1, 1}},
    {pump_calls_seat, 1, {{-1, 8}}, {-1, 72}},
    {pump_calls_reject, 2, {{-1, 72}, {-1, 12}}, {-1, 0}},
    {pump_calls_kind, 1, {{pump_scenario, 0}}, {-1, 3}},
    {pump_calls_notify, 2, {{-1, 7}, {-1, 3}}, {-1, 0}},
    {pump_calls_leave, 0, {}, {-1, 0}},
    {pump_calls_open_end, 1, {{-1, 159}}, {-1, 0}},
    {pump_calls_render, 0, {}, {-1, 0}},
    {pump_calls_mark, 2, {{pump_game, 97824}, {-1, 21}}, {-1, 0}},
    {pump_calls_step, 0, {}, {-1, 0}},
    {pump_calls_seconds, 0, {}, {-1, 0}},
    {pump_calls_stop, 0, {}, {-1, 0}},
    {pump_calls_kind, 1, {{pump_scenario, 0}}, {-1, 3}},
    {pump_calls_host, 0, {}, {-1, 1}},
    {pump_calls_prepare, 0, {}, {-1, 0}},
    {pump_calls_count, 0, {}, {-1, 1}},
    {pump_calls_pending, 0, {}, {-1, 0}},
    {pump_calls_drop_seat, 0, {}, {-1, 257}},
    {pump_calls_open_end, 1, {{-1, 171}}, {-1, 0}},
};
// End of reference cases xyhkjnkphn.

void check_marks_and_windows() {
    for (const auto& c : pump_cases) {
        wipe();
        auto& match = hold.game;
        clear_pump(match);
        match.phase_timer.phase_marks = c.game_marks;
        match.link_flags = c.game_flags;
        match.mission = 1;
        match.players[9].occupied = c.game_last_taken;
        match.players[9].status = c.game_last_status;
        match.players[9].index = c.game_last_index;
        hold.infos[1].flags = c.other_info_flags;
        FrameClock count{c.frames, 0};
        const char* names[] = {
            "render",
            "mark",
            "step",
            "frame_seconds",
            "stop",
            "kind",
            "leave",
            "open_end",
            "host",
            "notify",
            "prepare",
            "drops",
            "pending",
            "seat",
            "reject",
            "drop_seat"
        };
        for (unsigned i = 0; i < c.call_count; ++i) {
            const auto& call = pump_calls[c.first_call + i];
            if (call.called == pump_calls_kind)
                g_pump.kinds[g_pump.kind_n++] = static_cast<uint32_t>(call.result.offset);
            if (call.called == pump_calls_drop_seat)
                g_pump.seat = static_cast<uint32_t>(call.result.offset);
            if (call.called == pump_calls_count)
                g_pump.drops = static_cast<int32_t>(call.result.offset);
            if (call.called == pump_calls_pending)
                g_pump.pending = static_cast<int32_t>(call.result.offset);
            if (call.called == pump_calls_host)
                g_pump.host = static_cast<uint32_t>(call.result.offset);
        }
        sim_pump_match_frame(match, count, frame_step(), seat_hooks(), pump_hooks());
        OA_CHECK(c.frames_written && count.frames == c.frames_after);
        auto flags = c.game_flags;
        uint8_t high = 0;
        for (unsigned i = 0; i < c.change_count; ++i) {
            const auto& change = pump_changes[c.first_change + i];
            if (change.buffer == pump_game) {
                OA_CHECK(change.offset == offsetof(KingdomsGame, link_flags));
                flags = change.value;
            } else {
                OA_CHECK(
                    change.buffer == pump_block &&
                    change.offset == offsetof(KingdomsPlayerInfo, flags_hi)
                );
                high = change.value;
            }
        }
        OA_CHECK(match.link_flags == flags);
        OA_CHECK(hold.infos[0].flags_hi == high);
        int at = 0;
        for (unsigned i = 0; i < c.call_count; ++i) {
            const auto& call = pump_calls[c.first_call + i];
            if (call.called == pump_calls_stop) {
                OA_CHECK(g_pump.match.autostop_seen == 1);
                OA_CHECK(g_pump.match.autostop_count == call.result.offset);
                continue;
            }
            const char* expected = names[call.called];
            if (call.called == pump_calls_open_end && call.arguments[0].offset == 171)
                expected = "open_drop";
            OA_CHECK(at < g_pump.log.count && std::strcmp(g_pump.log.names[at], expected) == 0);
            if (call.called == pump_calls_seat)
                OA_CHECK(g_pump.seat_args[0] == call.arguments[0].offset);
            if (call.called == pump_calls_reject) {
                OA_CHECK(g_pump.reject_ids[0] == call.arguments[0].offset);
                OA_CHECK(g_pump.reject_reasons[0] == call.arguments[1].offset);
            }
            ++at;
            if (call.called == pump_calls_mark) {
                OA_CHECK(call.arguments[0].offset == offsetof(KingdomsGame, phase_timer));
                OA_CHECK(
                    match.phase_timer.accum[call.arguments[1].offset].low ==
                    static_cast<uint32_t>(g_pump.cycles)
                );
            }
            if (call.called == pump_calls_notify) {
                OA_CHECK(g_pump.notify_a == call.arguments[0].offset);
                OA_CHECK(g_pump.notify_b == call.arguments[1].offset);
            }
            if (call.called == pump_calls_open_end) {
                if (call.arguments[0].offset == 171)
                    OA_CHECK(g_pump.drop_block == call.result.offset);
                else
                    OA_CHECK(
                        call.arguments[0].offset == 159 && g_pump.end_block == call.result.offset
                    );
            }
        }
        OA_CHECK(at == g_pump.log.count);
    }
    wipe();
    KingdomsGame& game = hold.game;
    clear_pump(game);
    FrameClock clock{};
    game.phase_timer.phase_marks = 1;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.mark_n == 2);
    OA_CHECK(game.phase_timer.accum[21].low == 4u);
    OA_CHECK(game.phase_timer.sample_lo == 4u);

    clear_pump(game);
    game.link_flags = 0x0002u;
    game.restart = 1;
    game.phase_timer.phase_marks = 1;
    g_pump.kinds[0] = 4;
    g_pump.kinds[1] = 1;
    g_pump.kind_n = 2;
    g_pump.end_block = 0;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.mark_n == 1);
    OA_CHECK(g_pump.end_n == 1);
    OA_CHECK(g_pump.phase_n == 0);
    OA_CHECK(g_pump.saved_n == 0);

    clear_pump(game);
    game.link_flags = 0x0002u;
    game.restart = 1;
    game.phase_timer.phase_marks = 1;
    g_pump.kinds[0] = 4;
    g_pump.kinds[1] = 1;
    g_pump.kind_n = 2;
    g_pump.end_block = 0x1234u;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.end_n == 1);
    OA_CHECK(g_pump.mark_n == 1);
    OA_CHECK(g_pump.phase_n == 0);
}

void check_host_drop() {
    wipe();
    KingdomsGame& game = hold.game;
    game.local_seat = 0;
    clear_pump(game);
    FrameClock clock{};
    game.link_flags = 0x0002u;
    game.phase_timer.phase_marks = 1;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 0;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.prepare_n == 0);
    OA_CHECK(g_pump.notify_n == 0);
    OA_CHECK(g_pump.mark_n == 2);

    clear_pump(game);
    game.link_flags = 0x0002u;
    game.phase_timer.phase_marks = 1;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 1;
    g_pump.drops = 0;
    g_pump.pending = 1;
    g_pump.end_block = 0;
    game.players[0].send_block = 0;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(word_bit(hold.infos[0].flags_hi, 0x01u) != 0u);
    OA_CHECK(g_pump.prepare_n == 1);
    OA_CHECK(g_pump.notify_n == 1);
    OA_CHECK(g_pump.notify_a == 7u);
    OA_CHECK(g_pump.notify_b == 3u);
    OA_CHECK(g_pump.drop_open_n == 0);
    OA_CHECK(word_bit(game.link_flags, 0x0010u) == 0u);
    OA_CHECK(g_pump.end_n == 1);
    OA_CHECK(g_pump.mark_n == 1);

    clear_pump(game);
    game.link_flags = 0x0002u;
    hold.infos[0].flags_hi = 0;
    game.phase_timer.phase_marks = 1;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 1;
    g_pump.drops = 2;
    g_pump.pending = 1;
    g_pump.drop_block = 0x55u;
    game.players[0].send_block = 0;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.flag_value == 1u);
    OA_CHECK(g_pump.drop_open_n == 1);
    OA_CHECK(word_bit(game.link_flags, 0x0010u) != 0u);
    OA_CHECK(g_pump.notify_n == 0);
    OA_CHECK(g_pump.mark_n == 1);

    clear_pump(game);
    game.link_flags = 0x0002u;
    hold.infos[0].flags_hi = 0;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 1;
    g_pump.drops = 2;
    g_pump.pending = 1;
    game.players[0].send_block = 1;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.notify_n == 1);
    OA_CHECK(g_pump.drop_open_n == 0);
    OA_CHECK(word_bit(game.link_flags, 0x0010u) == 0u);

    clear_pump(game);
    game.link_flags = 0x0002u;
    hold.infos[0].flags_hi = 0;
    game.players[0].send_block = 0;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 1;
    g_pump.drops = -1;
    g_pump.pending = 1;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.notify_n == 1);
    OA_CHECK(word_bit(game.link_flags, 0x0010u) == 0u);

    clear_pump(game);
    game.link_flags = 0x0002u;
    hold.infos[0].flags_hi = 0;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 1;
    g_pump.drops = 2;
    g_pump.pending = 0;
    g_pump.seat = 2;
    hold.infos[2].flags = 1;
    g_pump.drop_block = 0x55u;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.flag_value == 0u);
    OA_CHECK(word_bit(game.link_flags, 0x0010u) != 0u);
    OA_CHECK(g_pump.notify_n == 0);

    clear_pump(game);
    game.link_flags = 0x0012u;
    hold.infos[0].flags_hi = 0x01u;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 1;
    g_pump.drops = 5;
    game.players[1].occupied = 1;
    game.players[1].status = 2;
    game.players[1].index = 4;
    game.players[1].unit_limit = 3;
    game.players[1].units_built = 0;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.drop_n == 1);
    OA_CHECK(g_pump.reject_n == 0);
    OA_CHECK(g_pump.leave_n == 0);
    OA_CHECK(g_pump.notify_n == 0);

    // The open bit is set and no drop is pending: the seats are walked.
    clear_pump(game);
    game.link_flags = 0x0012u;
    hold.infos[0].flags_hi = 0x01u;
    g_pump.kinds[0] = 3;
    g_pump.kinds[1] = 3;
    g_pump.kind_n = 2;
    g_pump.host = 1;
    g_pump.drops = 0;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.drop_n == 1);
    OA_CHECK(g_pump.reject_n == 1);
    OA_CHECK(g_pump.seat_args[0] == 4u);
    OA_CHECK(g_pump.notify_n == 1);
    OA_CHECK(g_pump.leave_n == 1);

    clear_pump(game);
    game.link_flags = 0x0012u;
    hold.infos[0].flags_hi = 0;
    g_pump.kinds[0] = 3;
    g_pump.kinds[1] = 3;
    g_pump.kind_n = 2;
    g_pump.host = 1;
    g_pump.drops = -1;
    game.players[0].occupied = 1;
    game.players[0].status = 2;
    game.players[0].index = 4;
    game.players[0].unit_limit = 0;
    game.players[0].units_built = 0;
    game.players[1].occupied = 1;
    game.players[1].status = 2;
    game.players[1].index = 5;
    game.players[1].unit_limit = 0;
    game.players[1].units_built = 1;
    game.players[2].occupied = 1;
    game.players[2].status = 2;
    game.players[2].index = 6;
    game.players[2].unit_limit = 3;
    game.players[2].units_built = 1;
    game.players[3].occupied = 1;
    game.players[3].status = 1;
    game.players[3].index = 7;
    game.players[3].unit_limit = 0;
    game.players[3].units_built = 0;
    game.players[4].occupied = 0;
    game.players[4].status = 2;
    game.players[4].index = 8;
    game.players[5].occupied = 1;
    game.players[5].status = 2;
    game.players[5].index = 10;
    game.players[5].unit_limit = 0;
    game.players[5].units_built = 0;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.drop_n == 0);
    OA_CHECK(g_pump.reject_n == 2);
    OA_CHECK(g_pump.seat_args[0] == 4u);
    OA_CHECK(g_pump.seat_args[1] == 6u);
    OA_CHECK(g_pump.reject_ids[0] == 0x44u);
    OA_CHECK(g_pump.reject_reasons[0] == 0xcu);
    OA_CHECK(g_pump.reject_reasons[1] == 0xcu);
    OA_CHECK(g_pump.notify_n == 1);
    OA_CHECK(g_pump.notify_a == 7u);
    OA_CHECK(g_pump.notify_b == 3u);

    clear_pump(game);
    game.link_flags = 0x0012u;
    hold.infos[0].flags_hi = 0;
    g_pump.kinds[0] = 3;
    g_pump.kinds[1] = 4;
    g_pump.kind_n = 2;
    g_pump.host = 1;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.notify_n == 0);
    OA_CHECK(g_pump.leave_n == 1);
}

void check_restart() {
    wipe();
    KingdomsGame& game = hold.game;
    clear_pump(game);
    FrameClock clock{};
    game.restart = 1;
    game.player_count = 4;
    game.mission = 0x51u;
    g_pump.kinds[0] = 1;
    g_pump.kind_n = 1;
    g_pump.rewrite_players = true;
    g_pump.rewritten = 9;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(game.player_count == 9u);
    OA_CHECK(g_pump.saved_n == 1);
    OA_CHECK(g_pump.applied == 22u);
    OA_CHECK(g_pump.restored == 11u);
    OA_CHECK(g_pump.phase == 1);
    OA_CHECK(g_pump.reload_n == 0);

    clear_pump(game);
    game.player_count = 4;
    game.restart = 1;
    g_pump.kinds[0] = 4;
    g_pump.kinds[1] = 2;
    g_pump.kind_n = 2;
    g_pump.rewrite_players = true;
    g_pump.rewritten = 9;
    g_pump.name_text = "shore";
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(game.player_count == 4u);
    OA_CHECK(std::strcmp(g_pump.copied, "shore") == 0);
    OA_CHECK(g_pump.reload_n == 1);
    OA_CHECK(g_pump.after_n == 10);
    OA_CHECK(g_pump.phase == 1);
    OA_CHECK(g_pump.saved_n == 0);

    clear_pump(game);
    game.restart = 1;
    g_pump.kinds[0] = 4;
    g_pump.kind_n = 1;
    g_pump.rewrite_players = false;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.leave_n == 0);
    OA_CHECK(g_pump.reload_n == 0);
    OA_CHECK(g_pump.phase_n == 0);

    clear_pump(game);
    game.restart = 1;
    game.player_count = 4;
    g_pump.kinds[0] = 2;
    g_pump.kind_n = 1;
    g_pump.rewrite_players = true;
    g_pump.rewritten = 9;
    char name_ok[256];
    for (int i = 0; i < 255; ++i)
        name_ok[i] = 'B';
    name_ok[255] = '\0';
    g_pump.name_text = name_ok;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
    OA_CHECK(g_pump.reload_n == 1);
    OA_CHECK(g_pump.copied_len == 255);
    OA_CHECK(g_pump.copied[0] == 'B');
    OA_CHECK(g_pump.copied[254] == 'B');
    OA_CHECK(g_pump.copied[255] == '\0');
}

#ifndef _WIN32
void expect_abort(void (*body)(), const char* text) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        body();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256]{};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, text) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_unset_reader() {
    wipe();
    Stream stream;
    stream.put(1u, 16);
    BitCursor cursor{stream.words, 0, 0};
    oa::kingdoms::sim::map::MapWorld world{};
    oa::kingdoms::sim::map::FootprintHooks footprints{};
    ApplyHooks hooks{};
    sim_apply_full_unit_state(hold.env, cursor, hold.units[1], 4, world, footprints, hooks);
}

void abort_long_name() {
    wipe();
    KingdomsGame& game = hold.game;
    clear_pump(game);
    FrameClock clock{};
    game.restart = 1;
    g_pump.kinds[0] = 2;
    g_pump.kind_n = 1;
    static char name_long[257];
    for (char& byte : name_long)
        byte = 'A';
    name_long[256] = '\0';
    g_pump.name_text = name_long;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
}

void abort_null_name() {
    wipe();
    KingdomsGame& game = hold.game;
    clear_pump(game);
    FrameClock clock{};
    game.restart = 1;
    g_pump.kinds[0] = 2;
    g_pump.kind_n = 1;
    g_pump.name_text = nullptr;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
}

void abort_drop_seat() {
    wipe();
    KingdomsGame& game = hold.game;
    clear_pump(game);
    FrameClock clock{};
    game.link_flags = 0x0002u;
    game.local_seat = 0;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 1;
    g_pump.drops = 2;
    g_pump.pending = 0;
    g_pump.seat = 11;
    game.players[0].send_block = 0;
    sim_pump_match_frame(game, clock, frame_step(), seat_hooks(), pump_hooks());
}

void abort_unit_def() {
    wipe();
    hold.env.def_count = 3;
    hold.game.type_id_bits = 16;
    apply_type(hold.units[3], 3, 16, false, Body{});
}

void abort_missing_defs() {
    wipe();
    hold.env.defs = nullptr;
    apply_type(hold.units[3], 1, 16, false, Body{});
}

void abort_null_motion() {
    wipe();
    prepare_live(hold.units[3]);
    hold.units[3].motion = 1;
    g_apply.null_motion = true;
    apply_type(hold.units[3], 1, 16, false, Body{});
}

void check_aborts() {
    expect_abort(abort_unset_reader, "not implemented: read_bits\n");
    expect_abort(abort_long_name, "not implemented: mission name\n");
    expect_abort(abort_null_name, "not implemented: mission name\n");
    expect_abort(abort_drop_seat, "not implemented: unit seat\n");
    expect_abort(abort_missing_defs, "not implemented: unit def\n");
    expect_abort(abort_unit_def, "not implemented: unit def\n");
    expect_abort(abort_null_motion, "not implemented: unit motion\n");
}
#endif

} // namespace

int main() {
    check_names();
    check_clock();
    check_leaves();
    check_active_enemy();
    check_type_zero_and_skip();
    check_place();
    check_speed_and_level();
    check_fraction();
    check_spawn_and_carrier();
    check_moving_state();
    check_motion_and_wrap();
    check_shutdown();
    check_phase();
    check_timing();
    check_marks_and_windows();
    check_host_drop();
    check_restart();
#ifndef _WIN32
    check_aborts();
#endif
    std::printf("session checks done\n");
    return oa::test::check_exit_status();
}
