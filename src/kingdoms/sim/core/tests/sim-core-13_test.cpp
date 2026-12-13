// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A full unit state, hostile seats, shutting a match down, and one frame.
// Every expected value is a literal.

#include "oa/kingdoms/sim/core.hpp"
#include "oa/kingdoms/sim/core/session.hpp"

#include "oa/test/check.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#ifndef MAP_ANON
#define MAP_ANON MAP_ANONYMOUS
#endif
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPhaseTimer;
using oa::kingdoms::KingdomsPlayerInfo;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::core::session::ApplyHooks;
using oa::kingdoms::sim::core::session::BitCursor;
using oa::kingdoms::sim::core::session::CarryLink;
using oa::kingdoms::sim::core::session::FrameClock;
using oa::kingdoms::sim::core::session::PhaseHooks;
using oa::kingdoms::sim::core::session::PumpHooks;
using oa::kingdoms::sim::core::session::ReceivedMotion;
using oa::kingdoms::sim::core::session::ScriptMachineHold;
using oa::kingdoms::sim::core::session::ShutdownHooks;
using oa::kingdoms::sim::core::session::SpawnState;
using oa::kingdoms::sim::core::session::sim_apply_full_unit_state;
using oa::kingdoms::sim::core::session::sim_local_has_no_enemy;
using oa::kingdoms::sim::core::session::sim_local_unit_limit_zero;
using oa::kingdoms::sim::core::session::sim_local_unit_limit_zero_after_warmup;
using oa::kingdoms::sim::core::session::sim_no_active_enemy_after_warmup;
using oa::kingdoms::sim::core::session::sim_pump_match_frame;
using oa::kingdoms::sim::core::session::sim_set_match_phase_3;
using oa::kingdoms::sim::core::session::sim_shutdown_match;

constexpr uintptr_t k_low = 0x30000000u;
constexpr std::size_t k_low_bytes = 0x10000u;
constexpr const char* k_timing = "c:\\TAKTimings.txt";

struct Arena {
    uint8_t* base = nullptr;
    std::size_t used = 0;
    bool ready = false;

    bool open() {
        if (ready)
            return true;
#ifdef _WIN32
        return false;
#else
        void* page = mmap(
            reinterpret_cast<void*>(k_low),
            k_low_bytes,
            PROT_READ | PROT_WRITE,
            MAP_PRIVATE | MAP_ANON | MAP_FIXED,
            -1,
            0
        );
        if (page == MAP_FAILED)
            return false;
        base = static_cast<uint8_t*>(page);
        std::memset(base, 0, k_low_bytes);
        ready = true;
        return true;
#endif
    }

    void reset() { used = 0; }

    template <typename T>
    T* take(int count = 1) {
        const std::size_t align = alignof(T);
        const std::size_t start = (used + align - 1u) & ~(align - 1u);
        const std::size_t bytes = sizeof(T) * static_cast<std::size_t>(count);
        if (base == nullptr || start + bytes > k_low_bytes)
            return nullptr;
        used = start + bytes;
        auto* out = reinterpret_cast<T*>(base + start);
        for (int index = 0; index < count; ++index)
            out[index] = T{};
        return out;
    }
};

Arena g_arena;

oa::kingdoms::oa_ref32 low_ref(const void* pointer) {
    return static_cast<oa::kingdoms::oa_ref32>(reinterpret_cast<uintptr_t>(pointer));
}

bool file_absent(const char* path) {
#ifdef _WIN32
    (void)path;
    return true;
#else
    return access(path, F_OK) != 0;
#endif
}

void drop_timing_file() {
    std::remove(k_timing);
}

KingdomsGame& fresh_game() {
    static KingdomsGame game;
    std::memset(&game, 0, sizeof game);
    return game;
}

KingdomsUnit& fresh_unit() {
    static KingdomsUnit unit;
    std::memset(&unit, 0, sizeof unit);
    return unit;
}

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

uint32_t word_bit(uint32_t word, uint32_t bit) {
    return word & bit;
}

uint32_t low_mask(uint32_t width) {
    if (width >= 32u)
        return 0xffffffffu;
    return (1u << width) - 1u;
}

uint32_t read_bits_impl(BitCursor* cursor, uint32_t width) {
    const uint32_t bit = cursor->bit;
    if (bit + width < 32u) {
        const uint32_t value = (cursor->words[cursor->index] >> bit) & low_mask(width);
        cursor->bit = bit + width;
        return value;
    }
    if (bit == 0u && width >= 32u) {
        const uint32_t value = cursor->words[cursor->index];
        cursor->index += 1u;
        cursor->bit = 0;
        return value;
    }
    const uint32_t remain = 32u - bit;
    const uint32_t low = cursor->words[cursor->index] >> bit;
    cursor->index += 1u;
    const uint32_t high_width = width - remain;
    const uint32_t high = cursor->words[cursor->index] & low_mask(high_width);
    cursor->bit = high_width;
    return low | (high << remain);
}

int32_t read_signed_impl(BitCursor* cursor, uint32_t width) {
    uint32_t value = read_bits_impl(cursor, width);
    if (width > 0u && width < 32u && (value & (1u << (width - 1u))) != 0u)
        value |= ~0u << width;
    return static_cast<int32_t>(value);
}

int32_t scale_impl(uint32_t byte) {
    const int32_t shifted = static_cast<int32_t>(byte + 900u) << 16;
    volatile double product = static_cast<double>(shifted) * 0.001;
    return static_cast<int32_t>(product);
}

struct ApplyTrace {
    Log<32> log;
    int reads = 0;
    int signed_reads = 0;
    uint32_t scaled_byte = 0;
    int scale_n = 0;
    KingdomsUnit* place_unit = nullptr;
    int32_t place_x = 0;
    int32_t place_y = 0;
    int32_t place_z = 0;
    uint32_t place_occupy = 0;
    int place_n = 0;
    uint32_t spawn_seat = 0;
    SpawnState message{};
    int spawn_n = 0;
    KingdomsUnit* spawned = nullptr;
    uint32_t death_code = 0xffffffffu;
    int death_n = 0;
    int step_n = 0;
    const CarryLink* link = nullptr;
    uint32_t reparent_flag = 0;
    int reparent_n = 0;
    CarryLink saved_link{};
};

ApplyTrace g_apply;

void clear_apply() {
    g_apply = {};
}

uint32_t apply_read_bits(void*, BitCursor* cursor, uint32_t width) {
    g_apply.log.add("read_bits");
    g_apply.reads += 1;
    return read_bits_impl(cursor, width);
}

int32_t apply_read_signed(void*, BitCursor* cursor, uint32_t width) {
    g_apply.log.add("read_signed_bits");
    g_apply.signed_reads += 1;
    return read_signed_impl(cursor, width);
}

int32_t apply_scale(void*, uint32_t byte) {
    g_apply.log.add("scale_speed");
    g_apply.scaled_byte = byte;
    g_apply.scale_n += 1;
    return scale_impl(byte);
}

void apply_place(void*, KingdomsUnit& unit, int32_t x, int32_t y, int32_t z, uint32_t occupy) {
    g_apply.log.add("place");
    g_apply.place_unit = &unit;
    g_apply.place_x = x;
    g_apply.place_y = y;
    g_apply.place_z = z;
    g_apply.place_occupy = occupy;
    g_apply.place_n += 1;
}

KingdomsUnit* apply_spawn(void*, uint32_t seat, const SpawnState* message) {
    g_apply.log.add("spawn");
    g_apply.spawn_seat = seat;
    std::memcpy(&g_apply.message, message, sizeof g_apply.message);
    g_apply.spawn_n += 1;
    return g_apply.spawned;
}

void apply_death(void*, KingdomsUnit&, uint32_t code) {
    g_apply.log.add("send_death");
    g_apply.death_code = code;
    g_apply.death_n += 1;
}

void apply_step(void*, KingdomsUnit&) {
    g_apply.log.add("step_unit");
    g_apply.step_n += 1;
}

void apply_reparent(void*, const CarryLink* link, uint32_t flag) {
    g_apply.log.add("reparent");
    g_apply.link = link;
    g_apply.saved_link = *link;
    g_apply.reparent_flag = flag;
    g_apply.reparent_n += 1;
}

void apply_activity(void*, KingdomsUnit& unit, uint32_t value, uint32_t mode) {
    g_apply.log.add("set_activity");
    if (mode != 0u)
        unit.activity = static_cast<uint8_t>(unit.activity | (value & 0xffu));
    else
        unit.activity = static_cast<uint8_t>((~value) & unit.activity);
}

ApplyHooks apply_hooks() {
    ApplyHooks hooks{};
    hooks.context = &g_apply;
    hooks.read_bits = apply_read_bits;
    hooks.read_signed_bits = apply_read_signed;
    hooks.scale_speed = apply_scale;
    hooks.place = apply_place;
    hooks.spawn = apply_spawn;
    hooks.send_death = apply_death;
    hooks.step_unit = apply_step;
    hooks.reparent = apply_reparent;
    hooks.set_activity = apply_activity;
    return hooks;
}

struct World {
    KingdomsGame* game = nullptr;
    KingdomsUnit* unit = nullptr;
    KingdomsUnitDef* defs = nullptr;
    ScriptMachineHold* script = nullptr;
    KingdomsUnit* other = nullptr;
    ScriptMachineHold* other_script = nullptr;
};

World make_world() {
    g_arena.reset();
    clear_apply();
    World world;
    world.game = &fresh_game();
    world.unit = &fresh_unit();
    world.defs = g_arena.take<KingdomsUnitDef>(4);
    world.script = g_arena.take<ScriptMachineHold>();
    world.other = g_arena.take<KingdomsUnit>();
    world.other_script = g_arena.take<ScriptMachineHold>();
    world.game->type_id_bits = 4;
    world.game->unit_defs = low_ref(world.defs);
    world.unit->type_index = 1;
    world.unit->slot_index = 7;
    world.unit->seat_byte = 2;
    world.unit->flags = 0x01000000u;
    world.unit->def = low_ref(&world.defs[1]);
    world.unit->script_machine = low_ref(world.script);
    world.script->kept = 3;
    world.script->cleared = 7;
    world.defs[1].experience = 2;
    world.other->def = world.unit->def;
    world.other->script_machine = low_ref(world.other_script);
    world.other->slot_index = 9;
    world.other_script->cleared = 4;
    return world;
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
    if (body.motion) {
        stream.put(0x80000001u, 32);
        stream.put(0x22222222u, 32);
        stream.put(0x33333333u, 32);
        stream.put(0x44444444u, 32);
        stream.put(1u, 1);
        stream.put(1u, 1);
    }
}

void apply_stream(World& world, Stream& stream, uint32_t experience_bits) {
    BitCursor cursor{stream.words, 0, 0};
    sim_apply_full_unit_state(*world.game, cursor, *world.unit, experience_bits, apply_hooks());
}

uint32_t float_bits(float value) {
    return std::bit_cast<uint32_t>(value);
}

float bits_float(uint32_t bits) {
    return std::bit_cast<float>(bits);
}

void check_names_empty() {
    OA_CHECK(oa::kingdoms::sim::core::session::not_implemented_routines().empty());
}

void check_leaves() {
    KingdomsGame& game = fresh_game();
    game.local_seat = 0;
    game.players[0].pos_d = 1;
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
    game.players[0].pos_d = 0;
    OA_CHECK(sim_local_has_no_enemy(game) == 0u);

    for (int seat = 0; seat < 11; ++seat)
        game.players[seat].unit_limit = 0;
    game.local_seat = 3;
    game.players[3].pos_d = 1;
    game.players[3].unit_limit = 8;
    OA_CHECK(sim_local_has_no_enemy(game) == 1u);

    game = fresh_game();
    game.local_seat = 1;
    OA_CHECK(sim_local_unit_limit_zero(game) == 0u);
    game.players[1].pos_d = 1;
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
    game.players[1].pos_d = 0;
    OA_CHECK(sim_local_unit_limit_zero_after_warmup(game) == 0u);
}

uint32_t active_enemy(
    uint32_t tick,
    int seat,
    uint32_t occupied,
    uint8_t status,
    uint8_t index,
    uint8_t flags_hi,
    uint32_t pos_d,
    uint16_t limit,
    uint8_t allied
) {
    g_arena.reset();
    KingdomsGame& game = fresh_game();
    auto* info = g_arena.take<KingdomsPlayerInfo>();
    OA_CHECK(info != nullptr);
    game.sim_tick = tick;
    game.local_seat = 0;
    game.players[seat].occupied = occupied;
    game.players[seat].status = status;
    game.players[seat].index = index;
    game.players[seat].player_info = low_ref(info);
    info->flags_hi = flags_hi;
    game.players[seat].pos_d = pos_d;
    game.players[seat].unit_limit = limit;
    game.players[0].allied[seat] = allied;
    return sim_no_active_enemy_after_warmup(game);
}

void check_active_enemy() {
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

void check_type_zero_and_skip(World& world) {
    Stream dead;
    dead.put(0, 4);
    world.unit->flags = 0;
    apply_stream(world, dead, 4);
    OA_CHECK(g_apply.death_n == 0);
    OA_CHECK(g_apply.step_n == 0);
    OA_CHECK(g_apply.reads == 1);

    clear_apply();
    Stream live;
    live.put(0, 4);
    world.unit->flags = 0x01000000u;
    apply_stream(world, live, 4);
    OA_CHECK(g_apply.death_n == 1);
    OA_CHECK(g_apply.death_code == 0u);
    OA_CHECK(g_apply.step_n == 0);

    clear_apply();
    Stream dying;
    dying.put(0, 4);
    world.unit->flags = 0x01000000u | 0x10000000u;
    apply_stream(world, dying, 4);
    OA_CHECK(g_apply.step_n == 1);
    OA_CHECK(g_apply.death_n == 0);

    clear_apply();
    Stream wide;
    world.game->type_id_bits = 32;
    wide.put(0x10000u, 32);
    world.unit->flags = 0x01000000u;
    apply_stream(world, wide, 4);
    OA_CHECK(g_apply.death_n == 1);
    world.game->type_id_bits = 4;

    clear_apply();
    Stream skip;
    skip.put(1, 4);
    skip.put(1, 1);
    world.unit->flags = 0x01000000u;
    world.unit->type_index = 1;
    apply_stream(world, skip, 4);
    OA_CHECK(g_apply.reads == 1);
    OA_CHECK(g_apply.place_n == 0);
    OA_CHECK(g_apply.spawn_n == 0);
}

void check_place(World& world) {
    clear_apply();
    world.unit->flags = 0x01000000u;
    world.unit->type_index = 1;
    world.unit->activity = 0;
    world.unit->bank = 0;
    world.defs[1].max_velocity = 0;
    world.defs[1].experience = 2;
    world.defs[1].special_flags = 0;
    world.script->cleared = 7;
    Stream stream;
    stream.put(1, 4);
    stream.put(0, 1);
    pack_body(stream, Body{});
    apply_stream(world, stream, 4);
    OA_CHECK(g_apply.place_n == 1);
    OA_CHECK(g_apply.spawn_n == 0);
    OA_CHECK(g_apply.place_x == static_cast<int32_t>(0x00ab0000));
    OA_CHECK(g_apply.place_y == static_cast<int32_t>(0x00cd0000));
    OA_CHECK(g_apply.place_z == static_cast<int32_t>(0x00120000));
    OA_CHECK(g_apply.place_occupy == 3u);
    OA_CHECK(g_apply.scale_n == 0);
    OA_CHECK(world.unit->bank == 0x3000u);
    OA_CHECK(world.unit->heading == 0x1000u);
    OA_CHECK(world.unit->pitch == 0x2000u);
    OA_CHECK(world.unit->speed_limit == 0);
    OA_CHECK(static_cast<uint16_t>(world.unit->health) == 0x9234u);
    OA_CHECK(world.unit->activity == 0x3cu);
    OA_CHECK(world.unit->experience == 5);
    OA_CHECK(world.script->cleared == 0u);
    OA_CHECK(world.script->kept == 3u);
    OA_CHECK(g_apply.reads == 12);
    OA_CHECK(word_bit(world.unit->flags, 0x800u) == 0u);
}

void check_speed_and_level(World& world) {
    clear_apply();
    world.defs[1].max_velocity = 1000;
    world.unit->activity = 0xffu;
    Stream fast;
    fast.put(1, 4);
    fast.put(0, 1);
    Body body;
    body.speed = true;
    pack_body(fast, body);
    apply_stream(world, fast, 4);
    OA_CHECK(g_apply.scale_n == 1);
    OA_CHECK(g_apply.scaled_byte == 0x81u);
    OA_CHECK(world.unit->speed_limit == 1028);
    OA_CHECK(world.unit->activity == 0x3cu);

    clear_apply();
    world.defs[1].max_velocity = -4;
    Stream negative;
    negative.put(1, 4);
    negative.put(0, 1);
    pack_body(negative, Body{});
    apply_stream(world, negative, 4);
    OA_CHECK(g_apply.scale_n == 0);
    OA_CHECK(world.unit->speed_limit == -4);

    clear_apply();
    world.defs[1].max_velocity = 0;
    world.defs[1].special_flags = 0x10u;
    world.unit->experience = 99;
    Stream veteran;
    veteran.put(1, 4);
    veteran.put(0, 1);
    pack_body(veteran, Body{});
    apply_stream(world, veteran, 4);
    OA_CHECK(world.unit->experience == 99);

    clear_apply();
    world.defs[1].special_flags = 0;
    world.unit->experience = 0;
    Stream narrow;
    narrow.put(1, 4);
    narrow.put(0, 1);
    Body three;
    three.level = 1;
    three.level_bits = 3;
    pack_body(narrow, three);
    narrow.put(1, 1);
    apply_stream(world, narrow, 3);
    OA_CHECK(world.unit->experience == 3);
}

void check_fraction(World& world) {
    world.defs[1].max_velocity = 0;
    world.defs[1].special_flags = 0;
    world.unit->flags = 0x01000002u;
    world.unit->build_remaining = bits_float(0x3f800000u);
    clear_apply();
    Stream full;
    full.put(1, 4);
    full.put(0, 1);
    Body body;
    body.fraction = 255;
    pack_body(full, body);
    apply_stream(world, full, 4);
    OA_CHECK(float_bits(world.unit->build_remaining) == 0x3f800000u);
    OA_CHECK(world.unit->flags == 0x01000802u);

    world.unit->flags = 0x01000002u;
    world.unit->build_remaining = 0;
    clear_apply();
    Stream zero;
    zero.put(1, 4);
    zero.put(0, 1);
    pack_body(zero, Body{});
    apply_stream(world, zero, 4);
    OA_CHECK(float_bits(world.unit->build_remaining) == 0u);
    OA_CHECK(world.unit->flags == 0x01000002u);

    world.unit->flags = 0x01000002u;
    world.unit->build_remaining = 0;
    clear_apply();
    Stream half;
    half.put(1, 4);
    half.put(0, 1);
    Body mid;
    mid.fraction = 128;
    pack_body(half, mid);
    apply_stream(world, half, 4);
    OA_CHECK(float_bits(world.unit->build_remaining) == 0x3f008081u);
    OA_CHECK(world.unit->flags == 0x01000802u);

    world.unit->flags = 0x01000002u;
    clear_apply();
    Stream same;
    same.put(1, 4);
    same.put(0, 1);
    pack_body(same, mid);
    apply_stream(world, same, 4);
    OA_CHECK(float_bits(world.unit->build_remaining) == 0x3f008081u);
    OA_CHECK(world.unit->flags == 0x01000002u);

    world.unit->flags = 0x01000002u;
    world.unit->build_remaining = bits_float(0x7fc00000u);
    clear_apply();
    Stream nan;
    nan.put(1, 4);
    nan.put(0, 1);
    pack_body(nan, mid);
    apply_stream(world, nan, 4);
    OA_CHECK(float_bits(world.unit->build_remaining) == 0x7fc00000u);
    OA_CHECK(world.unit->flags == 0x01000002u);
}

void check_spawn_and_carrier(World& world) {
    clear_apply();
    world.unit->flags = 0;
    world.unit->type_index = 1;
    world.unit->bank = 0x1111u;
    world.unit->health = 0x7777;
    world.script->cleared = 7;
    world.defs[1].max_velocity = 0;
    g_apply.spawned = nullptr;
    Stream missing;
    missing.put(2, 4);
    missing.put(0, 1);
    pack_body(missing, Body{});
    apply_stream(world, missing, 4);
    OA_CHECK(g_apply.spawn_n == 1);
    OA_CHECK(g_apply.place_n == 0);
    OA_CHECK(world.unit->health == 0x7777);
    OA_CHECK(world.script->cleared == 7u);
    OA_CHECK(g_apply.message.kind == 6u);
    OA_CHECK(g_apply.message.type_id == 2u);
    OA_CHECK(g_apply.message.slot == 7u);
    OA_CHECK(g_apply.message.occupy == 3u);
    OA_CHECK(g_apply.message.orientation == 0x10003000u);
    OA_CHECK(g_apply.message.pitch == 0x2000u);
    OA_CHECK(g_apply.message.pos_x == static_cast<int32_t>(0x00ab0000));
    OA_CHECK(g_apply.spawn_seat == 2u);

    clear_apply();
    g_apply.spawned = world.unit;
    world.unit->bank = 0x1111u;
    Stream same;
    same.put(2, 4);
    same.put(0, 1);
    pack_body(same, Body{});
    apply_stream(world, same, 4);
    OA_CHECK(world.unit->bank == 0x1111u);
    OA_CHECK(static_cast<uint16_t>(world.unit->health) == 0x9234u);
    OA_CHECK(world.script->cleared == 0u);

    clear_apply();
    g_apply.spawned = world.other;
    world.unit->bank = 0x1111u;
    world.unit->health = 0x7777;
    world.other->health = 0;
    world.other->activity = 0;
    world.other->experience = 0;
    world.script->cleared = 7;
    world.other_script->cleared = 4;
    Stream other;
    other.put(2, 4);
    other.put(0, 1);
    pack_body(other, Body{});
    apply_stream(world, other, 4);
    OA_CHECK(world.unit->bank == 0x1111u);
    OA_CHECK(world.unit->health == 0x7777);
    OA_CHECK(static_cast<uint16_t>(world.other->health) == 0x9234u);
    OA_CHECK(world.other->activity == 0x3cu);
    OA_CHECK(world.other->experience == 5);
    OA_CHECK(world.other_script->cleared == 0u);
    OA_CHECK(world.script->cleared == 7u);

    clear_apply();
    world.unit->flags = 0x01000000u;
    world.unit->type_index = 1;
    world.unit->health = 0x7777;
    world.unit->carrier = 1;
    Stream none;
    none.put(1, 4);
    none.put(0, 1);
    Body drop;
    drop.carrier = true;
    drop.other = 0;
    pack_body(none, drop);
    apply_stream(world, none, 4);
    OA_CHECK(g_apply.place_n == 0);
    OA_CHECK(g_apply.reparent_n == 0);
    OA_CHECK(world.unit->health == 0x7777);

    clear_apply();
    world.game->unit_array_begin = 0;
    world.game->unit_array_end = 0;
    Stream outside;
    outside.put(1, 4);
    outside.put(0, 1);
    Body far;
    far.carrier = true;
    far.other = 1;
    pack_body(outside, far);
    apply_stream(world, outside, 4);
    OA_CHECK(g_apply.place_n == 0);
    OA_CHECK(world.unit->health == 0x7777);

    auto* units = g_arena.take<KingdomsUnit>(3);
    OA_CHECK(units != nullptr);
    world.game->unit_array_begin = low_ref(&units[0]);
    world.game->unit_array_end = low_ref(&units[2]);
    units[1].flags = 0;
    clear_apply();
    Stream dead_carrier;
    dead_carrier.put(1, 4);
    dead_carrier.put(0, 1);
    pack_body(dead_carrier, far);
    apply_stream(world, dead_carrier, 4);
    OA_CHECK(g_apply.reparent_n == 0);
    OA_CHECK(g_apply.place_n == 0);
    OA_CHECK(world.unit->health == 0x7777);

    units[1].flags = 0x01000000u;
    world.unit->carrier = 1;
    world.unit->attach_piece = 0;
    clear_apply();
    Stream mismatch;
    mismatch.put(1, 4);
    mismatch.put(0, 1);
    pack_body(mismatch, far);
    apply_stream(world, mismatch, 4);
    OA_CHECK(g_apply.place_n == 1);
    OA_CHECK(g_apply.reparent_n == 1);
    OA_CHECK(g_apply.reparent_flag == 1u);
    OA_CHECK(g_apply.saved_link.slot == 7u);
    OA_CHECK(g_apply.saved_link.other == 1u);
    OA_CHECK(g_apply.saved_link.piece == static_cast<int8_t>(0x85));
    OA_CHECK(g_apply.saved_link.occupy == 3u);
    OA_CHECK(static_cast<uint16_t>(world.unit->health) == 0x9234u);

    world.unit->carrier = low_ref(&units[1]);
    world.unit->attach_piece = static_cast<int8_t>(0x85);
    world.unit->health = 0x7777;
    clear_apply();
    Stream matched;
    matched.put(1, 4);
    matched.put(0, 1);
    pack_body(matched, far);
    apply_stream(world, matched, 4);
    OA_CHECK(g_apply.reparent_n == 0);
    OA_CHECK(static_cast<uint16_t>(world.unit->health) == 0x9234u);

    world.unit->carrier = 1;
    world.unit->health = 0x7777;
    clear_apply();
    Stream detach;
    detach.put(1, 4);
    detach.put(0, 1);
    pack_body(detach, Body{});
    apply_stream(world, detach, 4);
    OA_CHECK(g_apply.reparent_n == 1);
    OA_CHECK(g_apply.saved_link.other == 0u);
    OA_CHECK(g_apply.saved_link.piece == static_cast<int8_t>(0xff));
    OA_CHECK(g_apply.saved_link.slot == 7u);
    OA_CHECK(g_apply.reparent_flag == 1u);
}

void check_motion_and_wrap(World& world) {
    auto* motion = g_arena.take<ReceivedMotion>();
    OA_CHECK(motion != nullptr);
    world.unit->motion = low_ref(motion);
    world.unit->flags = 0x01000000u;
    world.unit->type_index = 1;
    world.defs[1].max_velocity = 0;
    motion->flags = 0x0001u;
    clear_apply();
    Stream stream;
    stream.put(1, 4);
    stream.put(0, 1);
    Body body;
    body.motion = true;
    pack_body(stream, body);
    apply_stream(world, stream, 4);
    OA_CHECK(motion->extra == 0x80000001u);
    OA_CHECK(motion->low == 0x22222222u);
    OA_CHECK(motion->mid == 0x33333333u);
    OA_CHECK(motion->high == 0x44444444u);
    OA_CHECK(motion->flags == 0x1801u);
    OA_CHECK(g_apply.reads == 16);

    world.unit->motion = 0;
    clear_apply();
    Stream quiet;
    quiet.put(1, 4);
    quiet.put(0, 1);
    pack_body(quiet, Body{});
    apply_stream(world, quiet, 4);
    OA_CHECK(g_apply.reads == 12);

    world.game->type_id_bits = 31;
    world.unit->bank = 0;
    clear_apply();
    Stream wrapped;
    wrapped.put(1, 31);
    wrapped.put(0, 1);
    pack_body(wrapped, Body{});
    apply_stream(world, wrapped, 4);
    OA_CHECK(g_apply.place_n == 1);
    OA_CHECK(g_apply.place_x == static_cast<int32_t>(0x00ab0000));
    OA_CHECK(world.unit->heading == 0x1000u);
    world.game->type_id_bits = 4;
    world.unit->motion = 0;
}

struct ShutdownTrace {
    Log<24> log;
    uint32_t desktop_value = 0x11u;
    uint32_t child = 0x22u;
    uint32_t closed = 0;
    uint32_t dismissed = 0;
    uint32_t dismiss_code = 0;
    KingdomsPlayerInfo* not_used = nullptr;
    oa::kingdoms::KingdomsMessage* messages = nullptr;
    uint32_t settings = 0;
    uint32_t freed[4]{};
    int free_n = 0;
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

void shut_packets(void*) {
    g_shut.log.add("release_packets");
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
    hooks.context = &g_shut;
    hooks.desktop = shut_desktop;
    hooks.close_desktop = shut_close;
    hooks.release_present = shut_present;
    hooks.dismiss = shut_dismiss;
    hooks.release_palette = shut_palette;
    hooks.release_sound = shut_sound;
    hooks.release_map = shut_map;
    hooks.release_packets = shut_packets;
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

void expect_log(const Log<24>& log, const char* const* want, int count) {
    OA_CHECK(log.count == count);
    for (int i = 0; i < count && i < log.count && i < 24; ++i)
        OA_CHECK(std::strcmp(log.names[i], want[i]) == 0);
}

void check_shutdown() {
    KingdomsGame& game = fresh_game();
    game.input_block = 0x66u;
    g_shut = {};
    g_shut.child = 0x22u;
    sim_shutdown_match(game, 0x55u, shutdown_hooks());
    const char* full[] = {
        "desktop",
        "close_desktop",
        "release_present",
        "dismiss",
        "release_palette",
        "release_sound",
        "release_map",
        "release_packets",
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

    g_shut = {};
    g_shut.child = 0;
    sim_shutdown_match(game, 0x55u, shutdown_hooks());
    OA_CHECK(g_shut.log.times("dismiss") == 0);
    OA_CHECK(g_shut.log.times("release_settings") == 1);
    OA_CHECK(g_shut.freed[0] == 0x55u);

    g_shut = {};
    g_shut.child = 0x22u;
    sim_shutdown_match(game, 0, shutdown_hooks());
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
    uint32_t* alliance = nullptr;
    int alliance_n = 0;
    uint32_t alliance_byte = 0xffffffffu;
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

void phase_begin(void*, uint32_t* object, uint32_t byte) {
    g_phase.log.add("alliance_begin");
    g_phase.alliance = object;
    g_phase.alliance_byte = byte;
    g_phase.alliance_n += 1;
}

void phase_rebuild(void*, uint32_t* object) {
    g_phase.log.add("alliance_rebuild");
    OA_CHECK(object == g_phase.alliance);
    g_phase.alliance_n += 1;
}

void phase_finish(void*, uint32_t* object) {
    g_phase.log.add("alliance_finish");
    OA_CHECK(object == g_phase.alliance);
    g_phase.alliance_n += 1;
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
    hooks.context = &g_phase;
    hooks.session_kind = phase_kind;
    hooks.alliance_begin = phase_begin;
    hooks.alliance_rebuild = phase_rebuild;
    hooks.alliance_finish = phase_finish;
    hooks.set_phase = phase_store;
    return hooks;
}

void check_phase() {
    KingdomsGame& game = fresh_game();
    game.mission = 0x51u;
    game.match_phase = 77;
    g_phase = {};
    g_phase.game = &game;
    g_phase.kinds[0] = 1;
    g_phase.kind_n = 1;
    sim_set_match_phase_3(game, phase_hooks());
    OA_CHECK(g_phase.alliance_n == 0);
    OA_CHECK(g_phase.phase_n == 1);
    OA_CHECK(g_phase.phase == 3);
    OA_CHECK(game.match_phase == 3);

    game.match_phase = 77;
    g_phase = {};
    g_phase.game = &game;
    g_phase.kinds[0] = 2;
    g_phase.kind_n = 1;
    sim_set_match_phase_3(game, phase_hooks());
    OA_CHECK(g_phase.alliance_n == 3);
    OA_CHECK(g_phase.alliance_byte == 0u);
    OA_CHECK(g_phase.phase == 3);
    OA_CHECK(game.match_phase == 3);
}

struct PumpTrace {
    Log<40> log;
    int32_t autostop[4]{};
    int autostop_n = 0;
    int autostop_i = 0;
    double seconds = 0;
    uint32_t mapped = 0;
    uint32_t kinds[6]{};
    int kind_n = 0;
    int kind_i = 0;
    uint32_t window = 0;
    uint32_t found_id = 0;
    int show_n = 0;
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
    uint32_t mark_slots[4]{};
    int mark_n = 0;
    KingdomsPhaseTimer* timer = nullptr;
    int32_t phase = 0;
    int phase_n = 0;
    uint32_t saved = 11;
    uint32_t word = 22;
    uint32_t applied = 0;
    uint32_t restored = 0;
    int saved_n = 0;
    char copied[32]{};
    int reload_n = 0;
    int after_n = 0;
    int leave_n = 0;
    int debug_n = 0;
    int clock_n = 0;
    char debug[400]{};
    bool absent_at_debug = false;
    uint32_t flag_value = 0xffffffffu;
    int prepare_n = 0;
    KingdomsGame* game = nullptr;
    bool rewrite_players = false;
    uint16_t rewritten = 0;
    uint32_t name_ref = 0;
};

PumpTrace g_pump;

void clear_pump(KingdomsGame& game) {
    g_pump = {};
    g_pump.game = &game;
}

int32_t pump_autostop(void*) {
    g_pump.log.add("read_autostop");
    if (g_pump.autostop_i < g_pump.autostop_n)
        return g_pump.autostop[g_pump.autostop_i++];
    return 0;
}

double pump_seconds(void*) {
    g_pump.log.add("frame_seconds");
    g_pump.clock_n += 1;
    return g_pump.seconds;
}

uint32_t pump_mapped(void*) {
    g_pump.log.add("mapped_bytes");
    return g_pump.mapped;
}

void pump_debug(void*, const char* text) {
    g_pump.log.add("debug_line");
    g_pump.debug_n += 1;
    g_pump.absent_at_debug = file_absent(k_timing);
    std::snprintf(g_pump.debug, sizeof g_pump.debug, "%s", text);
}

uint32_t pump_kind(void*, uint32_t) {
    g_pump.log.add("session_kind");
    if (g_pump.kind_i < g_pump.kind_n)
        return g_pump.kinds[g_pump.kind_i++];
    if (g_pump.kind_n > 0)
        return g_pump.kinds[g_pump.kind_n - 1];
    return 0;
}

void pump_leave(void*) {
    g_pump.log.add("leave_match");
    g_pump.leave_n += 1;
    if (g_pump.rewrite_players)
        g_pump.game->player_count = g_pump.rewritten;
}

uint32_t pump_find(void*, uint32_t id) {
    g_pump.log.add("find_window");
    g_pump.found_id = id;
    return g_pump.window;
}

void pump_show(void*, uint32_t) {
    g_pump.log.add("show_window");
    g_pump.show_n += 1;
}

uint32_t pump_host(void*) {
    g_pump.log.add("host_still_connected");
    return g_pump.host;
}

void pump_prepare(void*) {
    g_pump.log.add("prepare_drop");
    g_pump.prepare_n += 1;
}

int32_t pump_drops(void*) {
    g_pump.log.add("drop_count");
    g_pump.drop_n += 1;
    return g_pump.drops;
}

int32_t pump_pending(void*) {
    g_pump.log.add("pending_drop");
    return g_pump.pending;
}

uint32_t pump_drop_seat(void*) {
    g_pump.log.add("drop_seat");
    return g_pump.seat;
}

void pump_flag(void*, uint32_t, uint32_t flag) {
    g_pump.log.add("set_window_flag");
    g_pump.flag_value = flag;
}

uint32_t pump_seat_id(void*, uint32_t seat) {
    g_pump.log.add("seat_id");
    if (g_pump.seat_n < 12)
        g_pump.seat_args[g_pump.seat_n] = seat;
    g_pump.seat_n += 1;
    return 0x40u + seat;
}

void pump_reject(void*, uint32_t id, uint32_t reason) {
    g_pump.log.add("reject_seat");
    if (g_pump.reject_n < 12) {
        g_pump.reject_ids[g_pump.reject_n] = id;
        g_pump.reject_reasons[g_pump.reject_n] = reason;
    }
    g_pump.reject_n += 1;
}

void pump_notify(void*, uint32_t first, uint32_t second) {
    g_pump.log.add("notify_drop");
    g_pump.notify_a = first;
    g_pump.notify_b = second;
    g_pump.notify_n += 1;
}

void pump_mark(void*, oa::kingdoms::KingdomsPhaseTimer& timer, uint32_t slot) {
    g_pump.log.add("mark_phase");
    g_pump.timer = &timer;
    if (g_pump.mark_n < 4)
        g_pump.mark_slots[g_pump.mark_n] = slot;
    g_pump.mark_n += 1;
}

uint32_t pump_saved(void*, uint32_t) {
    g_pump.log.add("mission_saved");
    g_pump.saved_n += 1;
    return g_pump.saved;
}

uint32_t pump_word(void*, uint32_t) {
    g_pump.log.add("mission_word");
    return g_pump.word;
}

void pump_apply(void*, uint32_t, uint32_t word) {
    g_pump.log.add("mission_apply");
    g_pump.applied = word;
}

void pump_restore(void*, uint32_t, uint32_t saved) {
    g_pump.log.add("mission_restore");
    g_pump.restored = saved;
}

uint32_t pump_name(void*, uint32_t) {
    g_pump.log.add("mission_name");
    return g_pump.name_ref;
}

void pump_reload(void*, uint32_t, const char* name) {
    g_pump.log.add("reload_named");
    std::snprintf(g_pump.copied, sizeof g_pump.copied, "%s", name);
    g_pump.reload_n += 1;
}

void pump_after(void*) {
    g_pump.log.add("after_reload");
    g_pump.after_n += 1;
}

void pump_render(void*) {
    g_pump.log.add("render_view");
}

void pump_frame(void*) {
    g_pump.log.add("pump_frame");
}

void pump_set_phase(void*, int32_t phase) {
    g_pump.log.add("set_phase");
    g_pump.phase = phase;
    g_pump.phase_n += 1;
    g_pump.game->match_phase = phase;
}

PumpHooks pump_hooks() {
    PumpHooks hooks{};
    hooks.context = &g_pump;
    hooks.render_view = pump_render;
    hooks.mark_phase = pump_mark;
    hooks.pump_frame = pump_frame;
    hooks.frame_seconds = pump_seconds;
    hooks.read_autostop = pump_autostop;
    hooks.mapped_bytes = pump_mapped;
    hooks.debug_line = pump_debug;
    hooks.session_kind = pump_kind;
    hooks.leave_match = pump_leave;
    hooks.find_window = pump_find;
    hooks.show_window = pump_show;
    hooks.host_still_connected = pump_host;
    hooks.prepare_drop = pump_prepare;
    hooks.drop_count = pump_drops;
    hooks.pending_drop = pump_pending;
    hooks.drop_seat = pump_drop_seat;
    hooks.set_window_flag = pump_flag;
    hooks.seat_id = pump_seat_id;
    hooks.reject_seat = pump_reject;
    hooks.notify_drop = pump_notify;
    hooks.mission_saved = pump_saved;
    hooks.mission_word = pump_word;
    hooks.mission_apply = pump_apply;
    hooks.mission_restore = pump_restore;
    hooks.mission_name = pump_name;
    hooks.reload_named = pump_reload;
    hooks.after_reload = pump_after;
    hooks.set_phase = pump_set_phase;
    return hooks;
}

void bind_info(KingdomsGame& game) {
    auto* info = g_arena.take<KingdomsPlayerInfo>();
    OA_CHECK(info != nullptr);
    game.players[game.local_seat].player_info = low_ref(info);
}

void check_timing() {
    drop_timing_file();
    g_arena.reset();
    KingdomsGame& game = fresh_game();
    clear_pump(game);
    bind_info(game);
    FrameClock clock{};
    clock.frames = 41;
    clock.started_at = 0;
    g_pump.autostop[0] = 60;
    g_pump.autostop[1] = 1;
    g_pump.autostop_n = 2;
    g_pump.seconds = 3.0;
    g_pump.mapped = 2048;
    g_pump.kinds[0] = 4;
    g_pump.kind_n = 1;
    g_pump.window = 0;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(clock.frames == 42u);
    OA_CHECK(g_pump.clock_n == 1);
    OA_CHECK(g_pump.debug_n == 1);
    OA_CHECK(g_pump.absent_at_debug);
    OA_CHECK(std::strstr(g_pump.debug, "42 frames in 3.000000 seconds for new TAK.") != nullptr);
    OA_CHECK(std::strstr(g_pump.debug, "2K mapped in.") != nullptr);
    OA_CHECK(std::strstr(g_pump.debug, "Time: ") != nullptr);
    OA_CHECK(word_bit(game.link_flags, 0x0002u) != 0u);
    OA_CHECK(g_pump.leave_n == 1);
    OA_CHECK(g_pump.found_id == 0x9fu);
    FILE* file = std::fopen(k_timing, "r");
    OA_CHECK(file != nullptr);
    if (file != nullptr) {
        char stored[800]{};
        const std::size_t got = std::fread(stored, 1, sizeof stored - 1, file);
        stored[got] = '\0';
        std::fclose(file);
        OA_CHECK(std::strstr(stored, "2K mapped in.") != nullptr);
    }
    drop_timing_file();

    clear_pump(game);
    game.link_flags = 0;
    clock.frames = 4;
    g_pump.autostop_n = 1;
    g_pump.autostop[0] = 0;
    g_pump.seconds = 3.0;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(clock.frames == 5u);
    OA_CHECK(g_pump.clock_n == 1);
    OA_CHECK(g_pump.log.times("read_autostop") == 1);
    OA_CHECK(g_pump.debug_n == 0);
    OA_CHECK(game.link_flags == 0u);
    OA_CHECK(g_pump.leave_n == 0);

    clear_pump(game);
    clock.frames = 1;
    g_pump.autostop[0] = 60;
    g_pump.autostop[1] = 100;
    g_pump.autostop_n = 2;
    g_pump.seconds = 3.0;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(g_pump.debug_n == 0);
    OA_CHECK(game.link_flags == 0u);

    clear_pump(game);
    g_pump.autostop[0] = 60;
    g_pump.autostop[1] = 1;
    g_pump.autostop_n = 2;
    g_pump.seconds = std::bit_cast<double>(0x7ff8000000000000ull);
    g_pump.kinds[0] = 4;
    g_pump.kind_n = 1;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(g_pump.debug_n == 1);
    OA_CHECK(word_bit(game.link_flags, 0x0002u) != 0u);
    drop_timing_file();
}

void check_marks_and_windows() {
    g_arena.reset();
    KingdomsGame& game = fresh_game();
    clear_pump(game);
    bind_info(game);
    FrameClock clock{};
    game.phase_timer.phase_marks = 1;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(g_pump.mark_n == 2);
    OA_CHECK(g_pump.mark_slots[0] == 0x15u);
    OA_CHECK(g_pump.mark_slots[1] == 0x15u);
    OA_CHECK(g_pump.timer == &game.phase_timer);

    clear_pump(game);
    game.link_flags = 0x0002u;
    game.restart = 1;
    game.phase_timer.phase_marks = 1;
    g_pump.kinds[0] = 4;
    g_pump.kind_n = 1;
    g_pump.window = 0;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(g_pump.mark_n == 2);
    OA_CHECK(g_pump.show_n == 0);
    OA_CHECK(g_pump.found_id == 0x9fu);
    OA_CHECK(g_pump.saved_n == 0);

    clear_pump(game);
    game.link_flags = 0x0002u;
    g_pump.kinds[0] = 4;
    g_pump.kind_n = 1;
    g_pump.window = 0x1234u;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(g_pump.show_n == 1);
    OA_CHECK(g_pump.mark_n == 1);
}

void check_host_drop() {
    g_arena.reset();
    KingdomsGame& game = fresh_game();
    game.local_seat = 0;
    clear_pump(game);
    bind_info(game);
    FrameClock clock{};
    game.link_flags = 0x0002u;
    game.phase_timer.phase_marks = 1;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 0;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(g_pump.prepare_n == 0);
    OA_CHECK(g_pump.notify_n == 0);
    OA_CHECK(g_pump.mark_n == 2);

    clear_pump(game);
    game.link_flags = 0x0002u;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 1;
    g_pump.drops = 0;
    g_pump.window = 0;
    sim_pump_match_frame(game, clock, pump_hooks());
    auto* info =
        reinterpret_cast<KingdomsPlayerInfo*>(static_cast<uintptr_t>(game.players[0].player_info));
    OA_CHECK((info->flags_hi & 0x01u) != 0u);
    OA_CHECK(g_pump.prepare_n == 1);
    OA_CHECK(g_pump.notify_n == 1);
    OA_CHECK(g_pump.notify_a == 7u);
    OA_CHECK(g_pump.notify_b == 3u);
    OA_CHECK(word_bit(game.link_flags, 0x0010u) == 0u);
    OA_CHECK(g_pump.found_id == 0x9fu);

    clear_pump(game);
    game.link_flags = 0x0002u;
    info->flags_hi = 0;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 1;
    g_pump.drops = 2;
    g_pump.pending = 1;
    g_pump.window = 0x55u;
    game.players[0].send_block = 0;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(g_pump.flag_value == 1u);
    OA_CHECK(g_pump.found_id == 0xabu);
    OA_CHECK(word_bit(game.link_flags, 0x0010u) != 0u);
    OA_CHECK(g_pump.notify_n == 0);
    OA_CHECK(g_pump.mark_n == 1);

    clear_pump(game);
    game.link_flags = 0x0002u;
    info->flags_hi = 0;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 1;
    g_pump.drops = 2;
    game.players[0].send_block = 1;
    g_pump.window = 0;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(g_pump.notify_n == 1);
    OA_CHECK(word_bit(game.link_flags, 0x0010u) == 0u);

    clear_pump(game);
    game.link_flags = 0x0002u;
    info->flags_hi = 0;
    game.players[0].send_block = 0;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 1;
    g_pump.drops = -1;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(g_pump.notify_n == 1);
    OA_CHECK(word_bit(game.link_flags, 0x0010u) == 0u);

    clear_pump(game);
    game.link_flags = 0x0002u;
    info->flags_hi = 0;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 1;
    g_pump.drops = 2;
    g_pump.pending = 0;
    g_pump.seat = 2;
    auto* seat_info = g_arena.take<KingdomsPlayerInfo>();
    OA_CHECK(seat_info != nullptr);
    game.players[2].player_info = low_ref(seat_info);
    seat_info->flags = 1;
    g_pump.window = 0x55u;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(g_pump.flag_value == 0u);
    OA_CHECK(word_bit(game.link_flags, 0x0010u) != 0u);
    OA_CHECK(g_pump.notify_n == 0);

    clear_pump(game);
    game.link_flags = 0x0012u;
    info->flags_hi = 0x01u;
    g_pump.kinds[0] = 3;
    g_pump.kind_n = 1;
    g_pump.host = 1;
    g_pump.drops = 5;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(g_pump.drop_n == 1);
    OA_CHECK(g_pump.reject_n == 0);
    OA_CHECK(g_pump.notify_n == 0);

    clear_pump(game);
    game.link_flags = 0x0012u;
    info->flags_hi = 0;
    g_pump.kinds[0] = 3;
    g_pump.kinds[1] = 3;
    g_pump.kind_n = 2;
    g_pump.host = 1;
    g_pump.drops = -1;
    game.players[0].occupied = 1;
    game.players[0].status = 2;
    game.players[0].index = 4;
    game.players[0].unit_limit = 0;
    game.players[0].pos_d = 0;
    game.players[1].occupied = 1;
    game.players[1].status = 2;
    game.players[1].index = 5;
    game.players[1].unit_limit = 0;
    game.players[1].pos_d = 1;
    game.players[2].occupied = 1;
    game.players[2].status = 2;
    game.players[2].index = 6;
    game.players[2].unit_limit = 3;
    game.players[2].pos_d = 1;
    game.players[3].occupied = 1;
    game.players[3].status = 1;
    game.players[3].index = 7;
    game.players[3].unit_limit = 0;
    game.players[3].pos_d = 0;
    game.players[4].occupied = 0;
    game.players[4].status = 2;
    game.players[4].index = 8;
    game.players[5].occupied = 1;
    game.players[5].status = 2;
    game.players[5].index = 10;
    game.players[5].unit_limit = 0;
    game.players[5].pos_d = 0;
    g_pump.window = 0;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(g_pump.drop_n == 0);
    OA_CHECK(g_pump.reject_n == 2);
    OA_CHECK(g_pump.seat_args[0] == 4u);
    OA_CHECK(g_pump.seat_args[1] == 6u);
    OA_CHECK(g_pump.reject_ids[0] == 0x44u);
    OA_CHECK(g_pump.reject_reasons[0] == 0xcu);
    OA_CHECK(g_pump.reject_reasons[1] == 0xcu);
    OA_CHECK(g_pump.notify_n == 0);

    clear_pump(game);
    game.link_flags = 0x0012u;
    info->flags_hi = 0;
    g_pump.kinds[0] = 3;
    g_pump.kinds[1] = 4;
    g_pump.kind_n = 2;
    g_pump.host = 1;
    g_pump.window = 0;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(g_pump.notify_n == 1);
    OA_CHECK(g_pump.notify_a == 7u);
    OA_CHECK(g_pump.notify_b == 3u);
}

void check_restart() {
    g_arena.reset();
    KingdomsGame& game = fresh_game();
    clear_pump(game);
    bind_info(game);
    FrameClock clock{};
    game.restart = 1;
    game.player_count = 4;
    game.mission = 0x51u;
    g_pump.kinds[0] = 1;
    g_pump.kind_n = 1;
    g_pump.rewrite_players = true;
    g_pump.rewritten = 9;
    sim_pump_match_frame(game, clock, pump_hooks());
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
    char* name = g_arena.take<char>(8);
    OA_CHECK(name != nullptr);
    std::memcpy(name, "shore", 6);
    g_pump.name_ref = low_ref(name);
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(game.player_count == 4u);
    OA_CHECK(std::strcmp(g_pump.copied, "shore") == 0);
    OA_CHECK(g_pump.reload_n == 1);
    OA_CHECK(g_pump.after_n == 1);
    OA_CHECK(g_pump.phase == 1);
    OA_CHECK(g_pump.saved_n == 0);

    clear_pump(game);
    game.restart = 1;
    g_pump.kinds[0] = 4;
    g_pump.kind_n = 1;
    g_pump.rewrite_players = false;
    sim_pump_match_frame(game, clock, pump_hooks());
    OA_CHECK(g_pump.leave_n == 0);
    OA_CHECK(g_pump.reload_n == 0);
    OA_CHECK(g_pump.phase_n == 0);
}

#ifndef _WIN32
void expect_unset_reader() {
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
        KingdomsGame& game = fresh_game();
        KingdomsUnit& unit = fresh_unit();
        uint32_t words[2]{};
        BitCursor cursor{words, 0, 0};
        ApplyHooks hooks{};
        sim_apply_full_unit_state(game, cursor, unit, 4, hooks);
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
    OA_CHECK(std::strcmp(buffer, "not implemented: read_bits\n") == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

void run_session() {
    OA_CHECK(g_arena.open());
    if (!g_arena.ready)
        return;
    check_names_empty();
    check_leaves();
    check_active_enemy();
    World world = make_world();
    OA_CHECK(world.defs != nullptr);
    OA_CHECK(world.script != nullptr);
    check_type_zero_and_skip(world);
    check_place(world);
    check_speed_and_level(world);
    check_fraction(world);
    check_spawn_and_carrier(world);
    check_motion_and_wrap(world);
    check_shutdown();
    check_phase();
    check_timing();
    check_marks_and_windows();
    check_host_drop();
    check_restart();
#ifndef _WIN32
    expect_unset_reader();
#endif
    drop_timing_file();
}

} // namespace

void check_session() {
    run_session();
}
