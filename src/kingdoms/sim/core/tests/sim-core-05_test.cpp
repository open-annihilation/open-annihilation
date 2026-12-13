// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mana, cloak, wind, names, and the game speed. Every expected value is a
// literal. A missing call ends the program and names what it was given.

#include "oa/kingdoms/sim/core/commands.hpp"

#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::core::cache::ObjectCache;
using oa::kingdoms::sim::core::commands::ActivityHooks;
using oa::kingdoms::sim::core::commands::CacheHooks;
using oa::kingdoms::sim::core::commands::ConsoleCommand;
using oa::kingdoms::sim::core::commands::ConsoleHooks;
using oa::kingdoms::sim::core::commands::GameSpeed;
using oa::kingdoms::sim::core::commands::HeadingVector;
using oa::kingdoms::sim::core::commands::ManaHooks;
using oa::kingdoms::sim::core::commands::SelectedUnit;
using oa::kingdoms::sim::core::commands::SelectionHooks;
using oa::kingdoms::sim::core::commands::UsageHooks;
using oa::kingdoms::sim::core::commands::sim_command_set_wind;
using oa::kingdoms::sim::core::commands::sim_copy_unit_def_name;
using oa::kingdoms::sim::core::commands::sim_heading_vector_negated;
using oa::kingdoms::sim::core::commands::sim_lower_game_speed;
using oa::kingdoms::sim::core::commands::sim_raise_game_speed;
using oa::kingdoms::sim::core::commands::sim_set_object_cache_scale;
using oa::kingdoms::sim::core::commands::sim_set_selected_experience;
using oa::kingdoms::sim::core::commands::sim_snap_game_speed;
using oa::kingdoms::sim::core::commands::sim_tick_mana_and_cloak;

[[nodiscard]] float bits_to_float(uint32_t pattern) noexcept {
    return std::bit_cast<float>(pattern);
}

[[nodiscard]] uint32_t float_bits(float value) noexcept {
    return std::bit_cast<uint32_t>(value);
}

struct ManaLog {
    int adds = 0;
    int spends = 0;
    float last_add = 0;
    float last_cost = 0;
    KingdomsUnit* unit = nullptr;
    bool drop_cloak = false;
};

struct ActivityLog {
    int count = 0;
    uint8_t bits[4]{};
    int32_t modes[4]{};
};

void add_clamped(void* context, float& current, float cap, float addend) noexcept {
    auto* log = static_cast<ManaLog*>(context);
    log->adds += 1;
    log->last_add = addend;
    const double sum = static_cast<double>(current) + static_cast<double>(addend);
    current = static_cast<float>(sum);
    if (sum > static_cast<double>(cap))
        current = cap;
    if (log->drop_cloak && log->unit != nullptr)
        log->unit->flags = 0x01000000u;
}

void spend_if_covered(void* context, float& current, float cost) noexcept {
    auto* log = static_cast<ManaLog*>(context);
    log->spends += 1;
    log->last_cost = cost;
    if (!(static_cast<double>(cost) > static_cast<double>(current))) {
        const double left = static_cast<double>(current) - static_cast<double>(cost);
        current = static_cast<float>(left);
    }
}

void send_activity(void* context, KingdomsUnit& unit, uint8_t bit, int32_t mode) noexcept {
    auto* log = static_cast<ActivityLog*>(context);
    if (log->count < 4) {
        log->bits[log->count] = bit;
        log->modes[log->count] = mode;
    }
    log->count += 1;
    if (mode == 0)
        unit.activity = static_cast<uint8_t>(unit.activity & static_cast<uint8_t>(~bit));
    else
        unit.activity = static_cast<uint8_t>(unit.activity | bit);
}

struct ManaWorld {
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    KingdomsGame game{};
    uint32_t cloak_wait = 0;
    ManaLog mana{};
    ActivityLog activity{};
};

void run_mana(ManaWorld& world) {
    world.mana.unit = &world.unit;
    ManaHooks mana{};
    mana.context = &world.mana;
    mana.add_clamped = add_clamped;
    mana.spend_if_covered = spend_if_covered;
    ActivityHooks activity{};
    activity.context = &world.activity;
    activity.send = send_activity;
    sim_tick_mana_and_cloak(
        world.unit, world.definition, world.game, world.cloak_wait, mana, activity
    );
}

void check_recharge(uint32_t build_bits, int adds) {
    ManaWorld world{};
    world.unit.flags = 0x01000000u;
    world.unit.build_remaining = bits_to_float(build_bits);
    world.unit.mana_current = 1.0f;
    world.unit.mana_max = 10.0f;
    world.definition.mana_recharge = 0.25f;
    run_mana(world);
    OA_CHECK(world.mana.adds == adds);
    OA_CHECK(world.mana.spends == 0);
    OA_CHECK(world.activity.count == 1);
    OA_CHECK(world.activity.bits[0] == 4);
    OA_CHECK(world.activity.modes[0] == 0);
    if (adds == 1) {
        OA_CHECK(world.mana.last_add == 0.25f);
        OA_CHECK(world.unit.mana_current == 1.25f);
    } else {
        OA_CHECK(world.unit.mana_current == 1.0f);
    }
}

void check_mana() {
    check_recharge(0x00000000u, 1);
    check_recharge(0x80000000u, 1);
    check_recharge(0x7fc00000u, 1);
    check_recharge(0x7f800001u, 1);
    check_recharge(0xff800001u, 1);
    check_recharge(0x00000001u, 0);
    check_recharge(0x7f800000u, 0);
    check_recharge(0xff800000u, 0);
    check_recharge(0x3f800000u, 0);
    check_recharge(0xbf800000u, 0);

    ManaWorld clamped{};
    clamped.unit.flags = 0x01000000u;
    clamped.unit.build_remaining = 0.0f;
    clamped.unit.mana_current = 9.5f;
    clamped.unit.mana_max = 10.0f;
    clamped.definition.mana_recharge = 1.0f;
    run_mana(clamped);
    OA_CHECK(clamped.unit.mana_current == 10.0f);

    ManaWorld standing{};
    standing.unit.flags = 0x01000200u;
    standing.unit.build_remaining = 1.0f;
    standing.unit.mana_current = 10.0f;
    standing.definition.cloak_cost = 3.0f;
    standing.definition.cloak_cost_moving = 9.0f;
    standing.cloak_wait = 4;
    standing.game.sim_tick = 4;
    run_mana(standing);
    OA_CHECK(standing.mana.adds == 0);
    OA_CHECK(standing.mana.spends == 1);
    OA_CHECK(standing.mana.last_cost == 3.0f);
    OA_CHECK(standing.unit.mana_current == 7.0f);
    OA_CHECK(standing.cloak_wait == 4);
    OA_CHECK(standing.activity.count == 1);
    OA_CHECK(standing.activity.bits[0] == 4);
    OA_CHECK(standing.activity.modes[0] == 1);
    OA_CHECK(standing.unit.activity == 4);

    for (uint32_t flags : {0x01000204u, 0x01000208u, 0x0100020cu}) {
        ManaWorld moving{};
        moving.unit.flags = flags;
        moving.unit.build_remaining = 1.0f;
        moving.unit.mana_current = 10.0f;
        moving.definition.cloak_cost = 3.0f;
        moving.definition.cloak_cost_moving = 9.0f;
        moving.game.sim_tick = 1;
        run_mana(moving);
        OA_CHECK(moving.mana.last_cost == 9.0f);
        OA_CHECK(moving.unit.mana_current == 1.0f);
        OA_CHECK(moving.activity.modes[0] == 1);
    }

    ManaWorld occupy{};
    occupy.unit.flags = 0x01000203u;
    occupy.unit.build_remaining = 1.0f;
    occupy.unit.mana_current = 10.0f;
    occupy.definition.cloak_cost = 3.0f;
    occupy.definition.cloak_cost_moving = 9.0f;
    occupy.game.sim_tick = 1;
    run_mana(occupy);
    OA_CHECK(occupy.mana.last_cost == 3.0f);
    OA_CHECK(occupy.unit.mana_current == 7.0f);

    ManaWorld low_bit{};
    low_bit.unit.flags = 0x01000201u;
    low_bit.unit.build_remaining = 1.0f;
    low_bit.unit.mana_current = 10.0f;
    low_bit.definition.cloak_cost = 3.0f;
    low_bit.definition.cloak_cost_moving = 9.0f;
    low_bit.game.sim_tick = 1;
    run_mana(low_bit);
    OA_CHECK(low_bit.mana.spends == 1);
    OA_CHECK(low_bit.mana.last_cost == 3.0f);

    ManaWorld equal{};
    equal.unit.flags = 0x01000200u;
    equal.unit.build_remaining = 1.0f;
    equal.unit.mana_current = 4.0f;
    equal.definition.cloak_cost = 4.0f;
    equal.game.sim_tick = 1;
    run_mana(equal);
    OA_CHECK(equal.mana.spends == 1);
    OA_CHECK(equal.unit.mana_current == 0.0f);
    OA_CHECK(equal.activity.modes[0] == 1);

    ManaWorld unordered{};
    unordered.unit.flags = 0x01000200u;
    unordered.unit.build_remaining = 1.0f;
    unordered.unit.mana_current = 10.0f;
    unordered.definition.cloak_cost = bits_to_float(0x7fc00000u);
    unordered.game.sim_tick = 1;
    run_mana(unordered);
    OA_CHECK(unordered.mana.spends == 1);
    OA_CHECK(unordered.activity.modes[0] == 1);
    OA_CHECK(unordered.activity.count == 1);

    ManaWorld unpaid{};
    unpaid.unit.flags = 0x01000200u;
    unpaid.unit.build_remaining = 1.0f;
    unpaid.unit.mana_current = 1.0f;
    unpaid.definition.cloak_cost = 5.0f;
    unpaid.game.sim_tick = 10;
    unpaid.cloak_wait = 0;
    run_mana(unpaid);
    OA_CHECK(unpaid.mana.spends == 0);
    OA_CHECK(unpaid.cloak_wait == 100);
    OA_CHECK(unpaid.activity.modes[0] == 0);
    OA_CHECK(unpaid.activity.bits[0] == 4);
    OA_CHECK(unpaid.unit.mana_current == 1.0f);

    ManaWorld later{};
    later.unit.flags = 0x01000200u;
    later.unit.build_remaining = 1.0f;
    later.unit.mana_current = 1.0f;
    later.definition.cloak_cost = 5.0f;
    later.game.sim_tick = 10;
    later.cloak_wait = 1000;
    run_mana(later);
    OA_CHECK(later.cloak_wait == 1000);
    OA_CHECK(later.activity.modes[0] == 0);

    ManaWorld wrapped{};
    wrapped.unit.flags = 0x01000200u;
    wrapped.unit.build_remaining = 1.0f;
    wrapped.unit.mana_current = 1.0f;
    wrapped.definition.cloak_cost = 5.0f;
    wrapped.game.sim_tick = 0xfffffffa;
    wrapped.cloak_wait = 0;
    run_mana(wrapped);
    OA_CHECK(wrapped.cloak_wait == 0x54u);

    ManaWorld wrapped_kept{};
    wrapped_kept.unit.flags = 0x01000200u;
    wrapped_kept.unit.build_remaining = 1.0f;
    wrapped_kept.unit.mana_current = 1.0f;
    wrapped_kept.definition.cloak_cost = 5.0f;
    wrapped_kept.game.sim_tick = 0xfffffffa;
    wrapped_kept.cloak_wait = 200;
    run_mana(wrapped_kept);
    OA_CHECK(wrapped_kept.cloak_wait == 200);

    ManaWorld waiting{};
    waiting.unit.flags = 0x01000200u;
    waiting.unit.build_remaining = 1.0f;
    waiting.unit.mana_current = 10.0f;
    waiting.definition.cloak_cost = 3.0f;
    waiting.game.sim_tick = 50;
    waiting.cloak_wait = 100;
    run_mana(waiting);
    OA_CHECK(waiting.mana.spends == 0);
    OA_CHECK(waiting.cloak_wait == 100);
    OA_CHECK(waiting.activity.modes[0] == 0);

    ManaWorld held{};
    held.unit.flags = 0x01000600u;
    held.unit.build_remaining = 1.0f;
    held.unit.mana_current = 10.0f;
    held.definition.cloak_cost = 3.0f;
    held.game.sim_tick = 1;
    run_mana(held);
    OA_CHECK(held.mana.spends == 0);
    OA_CHECK(held.activity.modes[0] == 0);

    ManaWorld open{};
    open.unit.flags = 0x01000000u;
    open.unit.build_remaining = 1.0f;
    open.unit.activity = 4;
    run_mana(open);
    OA_CHECK(open.mana.spends == 0);
    OA_CHECK(open.activity.modes[0] == 0);
    OA_CHECK(open.unit.activity == 0);

    ManaWorld dead{};
    dead.unit.flags = 0;
    dead.unit.build_remaining = 0.0f;
    dead.unit.mana_current = 2.0f;
    dead.definition.mana_recharge = 1.0f;
    run_mana(dead);
    OA_CHECK(dead.mana.adds == 0);
    OA_CHECK(dead.activity.count == 0);
    OA_CHECK(dead.unit.mana_current == 2.0f);

    ManaWorld marked{};
    marked.unit.flags = 0x00000001u;
    marked.unit.build_remaining = 0.0f;
    marked.unit.mana_current = 2.0f;
    marked.unit.mana_max = 10.0f;
    marked.definition.mana_recharge = 1.0f;
    run_mana(marked);
    OA_CHECK(marked.mana.adds == 0);
    OA_CHECK(marked.activity.count == 0);
    OA_CHECK(marked.unit.mana_current == 2.0f);

    ManaWorld far{};
    far.unit.flags = 0x01000200u;
    far.unit.build_remaining = 1.0f;
    far.unit.mana_current = 1.0f;
    far.definition.cloak_cost = 5.0f;
    far.game.sim_tick = 0x7ffffff0u;
    far.cloak_wait = 5;
    run_mana(far);
    OA_CHECK(far.cloak_wait == 0x8000004au);
    OA_CHECK(far.activity.modes[0] == 0);

    ManaWorld dropped{};
    dropped.unit.flags = 0x01000200u;
    dropped.unit.build_remaining = 0.0f;
    dropped.unit.mana_current = 10.0f;
    dropped.definition.mana_recharge = 1.0f;
    dropped.definition.cloak_cost = 3.0f;
    dropped.mana.drop_cloak = true;
    dropped.game.sim_tick = 1;
    run_mana(dropped);
    OA_CHECK(dropped.mana.adds == 1);
    OA_CHECK(dropped.mana.spends == 0);
    OA_CHECK(dropped.unit.flags == 0x01000000u);
    OA_CHECK(dropped.activity.modes[0] == 0);
}

void check_heading(uint16_t heading, int32_t magnitude, int32_t x, int32_t z) {
    const HeadingVector vector = sim_heading_vector_negated(heading, magnitude);
    OA_CHECK(vector.x == x);
    OA_CHECK(vector.y == 0);
    OA_CHECK(vector.z == z);
}

void check_heading() {
    check_heading(0, 65536, 0, -65536);
    check_heading(0x4000, 65536, -65536, 0);
    check_heading(0x8000, 65536, 0, 65536);
    check_heading(0xc000, 65536, 65536, 0);
    check_heading(0x2000, 65536, -46344, -46344);
    check_heading(0x1234, -80000, 34209, 72314);
}

struct FloatTokens {
    double values[4]{};
    int calls = 0;
    int32_t index = -1;
    double fallback = -1.0;
};

struct CacheLog {
    int calls = 0;
    const ObjectCache* object_cache = nullptr;
    bool held_when_reported = false;
};

double
token_float(void* context, const ConsoleCommand& command, int32_t index, double fallback) noexcept {
    auto* tokens = static_cast<FloatTokens*>(context);
    tokens->calls += 1;
    tokens->index = index;
    tokens->fallback = fallback;
    if (index < 0 || index >= command.count)
        return fallback;
    return tokens->values[index];
}

void report_cache_size(void* context) noexcept {
    auto* log = static_cast<CacheLog*>(context);
    log->calls += 1;
    log->held_when_reported = log->object_cache != nullptr && log->object_cache->held != nullptr;
}

void check_scale(int32_t count, double parsed, uint32_t want, int parses) {
    FloatTokens tokens{};
    tokens.values[0] = 4.0;
    tokens.values[1] = parsed;
    ConsoleCommand command{};
    command.count = count;
    ConsoleHooks console{};
    console.context = &tokens;
    console.token_float = token_float;
    int held_block = 0;
    ObjectCache object_cache{};
    object_cache.capacity = 0;
    object_cache.held = &held_block;
    CacheLog cache_log{};
    cache_log.object_cache = &object_cache;
    CacheHooks cache{};
    cache.context = &cache_log;
    cache.report_cache_size = report_cache_size;
    float scale = bits_to_float(0x3e800000u);
    sim_set_object_cache_scale(command, scale, object_cache, console, cache);
    OA_CHECK(float_bits(scale) == want);
    OA_CHECK(tokens.calls == parses);
    if (parses == 1) {
        OA_CHECK(tokens.index == 1);
        OA_CHECK(tokens.fallback == 0.0);
    }
    OA_CHECK(cache_log.calls == 1);
    OA_CHECK(cache_log.held_when_reported);
    OA_CHECK(object_cache.held == nullptr);
}

void check_scale() {
    check_scale(2, 0.5, 0x3f000000u, 1);
    check_scale(2, bits_to_float(0x3effffffu), 0x3f000000u, 1);
    check_scale(2, 0.0, 0x3f000000u, 1);
    check_scale(2, -1.0, 0x3f000000u, 1);
    check_scale(2, bits_to_float(0x7fc00000u), 0x3f000000u, 1);
    check_scale(2, 2.0, 0x40000000u, 1);
    check_scale(2, bits_to_float(0x7f800000u), 0x7f800000u, 1);
    check_scale(0, 0.25, 0x3f800000u, 0);
    check_scale(1, 0.25, 0x3f800000u, 0);
    check_scale(3, 0.25, 0x3f800000u, 0);
}

struct IntTokens {
    int32_t values[4]{};
    int calls = 0;
    int32_t indices[4]{};
    int32_t fallbacks[4]{};
};

struct UsageLog {
    int calls = 0;
    char text[64]{};
    int32_t second = -1;
    int32_t third = -1;
    int32_t fourth = -1;
};

int32_t
token_int(void* context, const ConsoleCommand& command, int32_t index, int32_t fallback) noexcept {
    auto* tokens = static_cast<IntTokens*>(context);
    if (tokens->calls < 4) {
        tokens->indices[tokens->calls] = index;
        tokens->fallbacks[tokens->calls] = fallback;
    }
    tokens->calls += 1;
    if (index < 0 || index >= command.count)
        return fallback;
    return tokens->values[index];
}

void print_line(
    void* context, const char* text, int32_t second, int32_t third, int32_t fourth
) noexcept {
    auto* log = static_cast<UsageLog*>(context);
    log->calls += 1;
    log->second = second;
    log->third = third;
    log->fourth = fourth;
    std::snprintf(log->text, sizeof log->text, "%s", text == nullptr ? "" : text);
}

struct Pick {
    SelectedUnit items[4]{};
    int count = 0;
    int cursor = 0;
    int saw_prior = 0;
    int32_t prior = 7;
};

bool next_selected(void* context, SelectedUnit& out) noexcept {
    auto* pick = static_cast<Pick*>(context);
    if (pick->cursor == 1 && pick->items[0].unit != nullptr &&
        pick->items[0].unit->experience == pick->prior)
        pick->saw_prior = 1;
    if (pick->cursor >= pick->count)
        return false;
    out = pick->items[pick->cursor];
    pick->cursor += 1;
    return true;
}

void prepare_unit(KingdomsUnit& unit, KingdomsUnitDef& definition, uint32_t step, uint32_t flags) {
    unit.experience = 7;
    unit.level_override = 0.0f;
    definition.experience = step;
    definition.special_flags = flags;
}

void check_level(int32_t count, int32_t token, int32_t cap, int32_t want) {
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    prepare_unit(unit, definition, 100, 0);
    IntTokens tokens{};
    tokens.values[0] = 99;
    tokens.values[1] = token;
    tokens.values[2] = 8;
    ConsoleCommand command{};
    command.count = count;
    ConsoleHooks console{};
    console.context = &tokens;
    console.token_int = token_int;
    Pick pick{};
    pick.count = 1;
    pick.items[0].unit = &unit;
    pick.items[0].definition = &definition;
    SelectionHooks selection{};
    selection.context = &pick;
    selection.next_selected = next_selected;
    SelectedUnit store[2]{};
    std::size_t stored = 99;
    sim_set_selected_experience(command, cap, store, stored, console, selection);
    OA_CHECK(stored == 1);
    OA_CHECK(store[0].unit == &unit);
    OA_CHECK(unit.experience == want);
    if (count >= 2) {
        OA_CHECK(tokens.calls == 1);
        OA_CHECK(tokens.indices[0] == 1);
        OA_CHECK(tokens.fallbacks[0] == 0);
    } else {
        OA_CHECK(tokens.calls == 0);
    }
}

void check_experience() {
    check_level(1, 4, 10, 1050);
    check_level(0, 4, 10, 1050);
    check_level(2, 4, 10, 450);
    check_level(3, 4, 10, 450);
    check_level(2, -5, 10, 50);
    check_level(2, 40, 10, 1050);
    check_level(2, 10, 10, 1050);
    check_level(1, 4, -3, -250);
    check_level(2, 0, 10, 50);

    KingdomsUnit first{};
    KingdomsUnit second{};
    KingdomsUnit third{};
    KingdomsUnitDef first_def{};
    KingdomsUnitDef second_def{};
    KingdomsUnitDef third_def{};
    prepare_unit(first, first_def, 100, 0);
    prepare_unit(second, second_def, 10, 0);
    prepare_unit(third, third_def, 100, 0);
    second.level_override = bits_to_float(0x3f800000u);
    IntTokens tokens{};
    tokens.values[1] = 4;
    ConsoleCommand command{};
    command.count = 2;
    ConsoleHooks console{};
    console.context = &tokens;
    console.token_int = token_int;
    Pick pick{};
    pick.count = 3;
    pick.items[0].unit = &first;
    pick.items[0].definition = &first_def;
    pick.items[1].unit = &second;
    pick.items[1].definition = &second_def;
    pick.items[2].unit = &third;
    pick.items[2].definition = &third_def;
    SelectionHooks selection{};
    selection.context = &pick;
    selection.next_selected = next_selected;
    SelectedUnit store[4]{};
    std::size_t stored = 0;
    sim_set_selected_experience(command, 10, store, stored, console, selection);
    OA_CHECK(stored == 3);
    OA_CHECK(pick.saw_prior == 1);
    OA_CHECK(first.experience == 450);
    OA_CHECK(second.experience == 7);
    OA_CHECK(third.experience == 450);

    KingdomsUnit kept{};
    KingdomsUnitDef kept_def{};
    prepare_unit(kept, kept_def, 100, 0x10u);
    Pick kept_pick{};
    kept_pick.count = 1;
    kept_pick.items[0].unit = &kept;
    kept_pick.items[0].definition = &kept_def;
    selection.context = &kept_pick;
    stored = 0;
    sim_set_selected_experience(command, 10, store, stored, console, selection);
    OA_CHECK(kept.experience == 7);
}

void check_wind_usage(int32_t count) {
    UsageLog usage_log{};
    UsageHooks usage{};
    usage.context = &usage_log;
    usage.print_line = print_line;
    ConsoleHooks console{};
    console.token_int = token_int;
    KingdomsGame game{};
    game.wind_speed = 7;
    game.wind_dir = 9;
    game.wind_x = 11;
    game.wind_y = 13;
    game.wind_next = 15;
    game.wind_changed = 0xab00;
    game.sim_tick = 1000;
    uint32_t generator = 577304129u;
    ConsoleCommand command{};
    command.count = count;
    sim_command_set_wind(command, game, generator, console, usage);
    OA_CHECK(usage_log.calls == 1);
    OA_CHECK(std::strcmp(usage_log.text, "usage : wind speed direction") == 0);
    OA_CHECK(usage_log.second == 2);
    OA_CHECK(usage_log.third == 0);
    OA_CHECK(usage_log.fourth == 10);
    OA_CHECK(game.wind_speed == 7);
    OA_CHECK(game.wind_dir == 9);
    OA_CHECK(game.wind_x == 11);
    OA_CHECK(game.wind_y == 13);
    OA_CHECK(game.wind_next == 15);
    OA_CHECK(game.wind_changed == 0xab00);
    OA_CHECK(generator == 577304129u);
}

void check_wind_store(
    uint32_t seed,
    int32_t speed,
    int32_t direction,
    int32_t want_x,
    int32_t want_y,
    int16_t want_dir,
    uint32_t tick,
    uint32_t want_next,
    uint32_t want_seed
) {
    IntTokens tokens{};
    tokens.values[0] = 99;
    tokens.values[1] = speed;
    tokens.values[2] = direction;
    ConsoleCommand command{};
    command.count = 3;
    ConsoleHooks console{};
    console.context = &tokens;
    console.token_int = token_int;
    UsageLog usage_log{};
    UsageHooks usage{};
    usage.context = &usage_log;
    usage.print_line = print_line;
    KingdomsGame game{};
    game.sim_tick = tick;
    game.wind_changed = 0xab00;
    uint32_t generator = seed;
    sim_command_set_wind(command, game, generator, console, usage);
    OA_CHECK(usage_log.calls == 0);
    OA_CHECK(tokens.calls == 2);
    OA_CHECK(tokens.indices[0] == 1);
    OA_CHECK(tokens.indices[1] == 2);
    OA_CHECK(tokens.fallbacks[0] == 0);
    OA_CHECK(tokens.fallbacks[1] == 0);
    OA_CHECK(game.wind_speed == speed);
    OA_CHECK(game.wind_dir == want_dir);
    OA_CHECK(game.wind_x == want_x);
    OA_CHECK(game.wind_y == want_y);
    OA_CHECK(game.wind_next == want_next);
    OA_CHECK(game.wind_changed == 0xab01);
    OA_CHECK(generator == want_seed);
}

void check_wind() {
    check_wind_usage(2);
    check_wind_usage(0);
    check_wind_usage(-1);
    check_wind_store(577304129u, 65536, 0x4000, 65536, 0, 0x4000, 1000, 1360, 1561853952u);
    check_wind_store(577304129u, 65536, 0, 0, 65536, 0, 1000, 1210, 1561853952u);
    check_wind_store(577304129u, 65536, 0x2000, 46344, 46344, 0x2000, 1000, 1360, 1561853952u);
    check_wind_store(
        577304129u, 65536, 0xc000, -65536, 0, static_cast<int16_t>(0xc000), 1000, 1210, 1561853952u
    );
    check_wind_store(
        577304129u, 65536, 0x8000, 0, -65536, static_cast<int16_t>(0x8000), 1000, 1210, 1561853952u
    );
    check_wind_store(577304129u, 0x100000, 0, 0, 0x100000, 0, 1000, 1210, 1561853952u);
    check_wind_store(577304129u, 100, 0x1ffff, 0, 100, -1, 1000, 1210, 1561853952u);
    check_wind_store(1691272428u, 65536, 0x4000, 65536, 0, 0x4000, 1000, 1150, 214761471u);
    check_wind_store(511833665u, 65536, 0x4000, 65536, 0, 0x4000, 1000, 1180, 214761472u);
    check_wind_store(3782276673u, 65536, 0x4000, 65536, 0, 0x4000, 1000, 1300, 1073741824u);
    check_wind_store(4028364353u, 65536, 0x4000, 65536, 0, 0x4000, 1000, 1420, 2147418112u);
    check_wind_store(577304129u, 65536, 0x4000, 65536, 0, 0x4000, 0xfffffff0u, 344, 1561853952u);
    check_wind_store(
        577304129u, 1600000001, 0x6000, 1131445313, -1131445313, 0x6000, 1000, 1360, 1561853952u
    );
}

struct NameStore {
    char destination[32]{};
    char canary = 'Q';
};

void check_one_name(const KingdomsUnitDef* table, uint32_t index, const char* want) {
    NameStore store{};
    std::memset(store.destination, 'Z', sizeof store.destination);
    sim_copy_unit_def_name(store.destination, table, index);
    OA_CHECK(std::strcmp(store.destination, want) == 0);
    OA_CHECK(store.destination[31] == '\0');
    OA_CHECK(store.canary == 'Q');
}

void check_names_copied() {
    KingdomsUnitDef table[2]{};
    std::snprintf(table[0].unitname, sizeof table[0].unitname, "Archer");
    std::snprintf(table[1].unitname, sizeof table[1].unitname, "Mage");
    check_one_name(table, 0, "Archer");
    check_one_name(table, 1, "Mage");
    check_one_name(table, 0x10000u, "Archer");
    check_one_name(table, 0x10001u, "Mage");

    std::snprintf(table[1].unitname, sizeof table[1].unitname, "Mage");
    std::memset(table[1].unitname + 5, 'q', 27);
    NameStore padded{};
    std::memset(padded.destination, 'Z', sizeof padded.destination);
    sim_copy_unit_def_name(padded.destination, table, 1);
    const char padded_want[32] = "Mage";
    OA_CHECK(std::memcmp(padded.destination, padded_want, 32) == 0);

    std::memset(table[0].unitname, 'A', sizeof table[0].unitname);
    table[0].description[0] = 'X';
    NameStore full{};
    std::memset(full.destination, 'Z', sizeof full.destination);
    sim_copy_unit_def_name(full.destination, table, 0);
    OA_CHECK(full.destination[30] == 'A');
    OA_CHECK(full.destination[31] == '\0');
    OA_CHECK(full.canary == 'Q');
    OA_CHECK(std::strlen(full.destination) == 31);
}

void check_speed() {
    GameSpeed speed{};
    KingdomsGame game{};
    speed.target = 4;
    speed.live = 1;
    game.clock_accum = bits_to_float(0x7fc00000u);
    sim_snap_game_speed(speed, game, 3);
    OA_CHECK(speed.target == 10);
    OA_CHECK(speed.live == 10);
    OA_CHECK(float_bits(game.clock_accum) == 0);

    speed.target = 7;
    speed.live = 2;
    game.clock_accum = 4.0f;
    sim_snap_game_speed(speed, game, 4);
    OA_CHECK(speed.target == 7);
    OA_CHECK(speed.live == 7);
    OA_CHECK(game.clock_accum == 0.0f);

    speed.target = 7;
    speed.live = 2;
    sim_snap_game_speed(speed, game, 2);
    OA_CHECK(speed.target == 7);
    OA_CHECK(speed.live == 7);

    speed.live = 6;
    speed.target = 7;
    sim_raise_game_speed(speed);
    OA_CHECK(speed.live == 7);
    sim_raise_game_speed(speed);
    OA_CHECK(speed.live == 7);
    speed.live = 9;
    sim_raise_game_speed(speed);
    OA_CHECK(speed.live == 9);
    speed.live = -1;
    speed.target = 0;
    sim_raise_game_speed(speed);
    OA_CHECK(speed.live == 0);
    speed.live = -2147483648;
    speed.target = -2147483647;
    sim_raise_game_speed(speed);
    OA_CHECK(speed.live == -2147483647);

    speed.live = 1;
    sim_lower_game_speed(speed);
    OA_CHECK(speed.live == 0);
    sim_lower_game_speed(speed);
    OA_CHECK(speed.live == 0);
    speed.live = -1;
    sim_lower_game_speed(speed);
    OA_CHECK(speed.live == -1);
    speed.live = -2147483648;
    sim_lower_game_speed(speed);
    OA_CHECK(speed.live == -2147483648);
}

void check_routine_names() {
    const auto names = oa::kingdoms::sim::core::commands::not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.empty());
    OA_CHECK(oa::kingdoms::sim::core::commands::commands_not_implemented.empty());
}

#ifndef _WIN32
void call_missing_recharge() {
    KingdomsUnit unit{};
    unit.flags = 0x01000000u;
    unit.build_remaining = 0.0f;
    KingdomsUnitDef definition{};
    KingdomsGame game{};
    uint32_t wait = 0;
    ManaHooks mana{};
    ActivityHooks activity{};
    sim_tick_mana_and_cloak(unit, definition, game, wait, mana, activity);
}

void call_missing_activity() {
    KingdomsUnit unit{};
    unit.flags = 0x01000000u;
    unit.build_remaining = 1.0f;
    KingdomsUnitDef definition{};
    KingdomsGame game{};
    uint32_t wait = 0;
    ManaHooks mana{};
    ActivityHooks activity{};
    sim_tick_mana_and_cloak(unit, definition, game, wait, mana, activity);
}

void call_full_selection() {
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    Pick pick{};
    pick.count = 2;
    pick.items[0].unit = &unit;
    pick.items[0].definition = &definition;
    pick.items[1] = pick.items[0];
    SelectionHooks selection{};
    selection.context = &pick;
    selection.next_selected = next_selected;
    ConsoleCommand command{};
    command.count = 1;
    ConsoleHooks console{};
    SelectedUnit store[1]{};
    std::size_t stored = 0;
    sim_set_selected_experience(command, 10, store, stored, console, selection);
}

void call_unset_selection() {
    ConsoleCommand command{};
    command.count = 1;
    ConsoleHooks console{};
    SelectionHooks selection{};
    SelectedUnit store[1]{};
    std::size_t stored = 0;
    sim_set_selected_experience(command, 10, store, stored, console, selection);
}

void call_unset_usage() {
    ConsoleCommand command{};
    command.count = 1;
    KingdomsGame game{};
    uint32_t generator = 1;
    ConsoleHooks console{};
    UsageHooks usage{};
    sim_command_set_wind(command, game, generator, console, usage);
}

void call_unset_spend() {
    KingdomsUnit unit{};
    unit.flags = 0x01000200u;
    unit.build_remaining = 1.0f;
    unit.mana_current = 5.0f;
    KingdomsUnitDef definition{};
    definition.cloak_cost = 1.0f;
    KingdomsGame game{};
    uint32_t wait = 0;
    ManaHooks mana{};
    ActivityHooks activity{};
    sim_tick_mana_and_cloak(unit, definition, game, wait, mana, activity);
}

void call_unset_token_int() {
    ConsoleCommand command{};
    command.count = 3;
    KingdomsGame game{};
    uint32_t generator = 1;
    ConsoleHooks console{};
    UsageHooks usage{};
    sim_command_set_wind(command, game, generator, console, usage);
}

void call_unset_token_float() {
    ConsoleCommand command{};
    command.count = 2;
    float scale = 0;
    ObjectCache object_cache{};
    ConsoleHooks console{};
    CacheHooks cache{};
    sim_set_object_cache_scale(command, scale, object_cache, console, cache);
}

void call_unset_cache_size() {
    ConsoleCommand command{};
    command.count = 1;
    float scale = 0;
    ObjectCache object_cache{};
    ConsoleHooks console{};
    CacheHooks cache{};
    sim_set_object_cache_scale(command, scale, object_cache, console, cache);
}

void expect_program_end(const char* expected, void (*call)()) {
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
        call();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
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
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

} // namespace

int main() {
    check_routine_names();
    check_mana();
    check_heading();
    check_scale();
    check_experience();
    check_wind();
    check_names_copied();
    check_speed();
#ifndef _WIN32
    expect_program_end("not implemented: util_add_clamped_to_cap\n", call_missing_recharge);
    expect_program_end("not implemented: net_send_unit_activity\n", call_missing_activity);
    expect_program_end("list full: selected units\n", call_full_selection);
    expect_program_end("not implemented: ui_hud_append_selected_units\n", call_unset_selection);
    expect_program_end("not implemented: net_handle_chat\n", call_unset_usage);
    expect_program_end("not implemented: util_spend_if_covered\n", call_unset_spend);
    expect_program_end("not implemented: console_get_token_int\n", call_unset_token_int);
    expect_program_end("not implemented: console_get_token_float\n", call_unset_token_float);
    expect_program_end("not implemented: object cache size\n", call_unset_cache_size);
#endif
    std::printf("commands checked\n");
    return oa::test::check_exit_status();
}
