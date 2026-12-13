// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The player walk, the timed effects on one unit, and the shutdown step.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/kingdoms/core/combat.hpp"
#include "oa/sim/unit_events.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

using namespace oa::kingdoms;
namespace walk = oa::kingdoms::sim::core::walk;
namespace map = oa::kingdoms::sim::map;

constexpr uint32_t walk_mark = 0x10u;
constexpr uint32_t walk_extra = 0x40u;
constexpr uint32_t walk_hold = 0x1000u;
constexpr uint32_t walk_alive = 0x01000000u;
constexpr uint32_t walk_dying = 0x10000000u;
constexpr uint32_t walk_shutdown = 0x20000000u;

struct Slot {
    oa_ref32 id = 0;
    void* pointer = nullptr;
};

struct Tally {
    int veteran = 0;
    int level = 0;
    int build = 0;
    int orders = 0;
    int send = 0;
    int present = 0;
    int remove = 0;
    int desktop = 0;
    int refresh = 0;
    int prepare = 0;
    int fly = 0;
    int option_calls = 0;
    int plots = 0;
    int visits = 0;
    int water = 0;
    int heal = 0;
    int script = 0;
    int excluded = 0;
    int key = 0;
    uint8_t option = 0;
    uint8_t finish_arg = 0;
    int32_t reach = 0;
    const int32_t* position = nullptr;
    KingdomsAdjust* adjusts[4] = {};
    int32_t modes[4] = {};
    int32_t place_x = 0;
    int32_t place_y = 0;
    int32_t place_z = 0;
    int32_t place_marks[5] = {};
    uint32_t place_id = 0;
    uint8_t place_seat = 0;
    float damage = 0.0f;
    int damage_kind = -1;
    int water_kind = -1;
    int water_zero = -1;
    int water_tail = -1;
    uint32_t water_arg = 0;
    char trace[512] = {};
    int trace_len = 0;
    char cells[80] = {};
    int cells_len = 0;
};

Tally g;
Slot g_slots[32];
int g_slot_count = 0;
map::MapPlot g_plots[16];
walk::ScriptMachine* g_machine = nullptr;
KingdomsUnit* g_worker = nullptr;

uint32_t fbits(float value) {
    return std::bit_cast<uint32_t>(value);
}

uint64_t dbits(double value) {
    return std::bit_cast<uint64_t>(value);
}

void note(const char* text) {
    const int length = static_cast<int>(std::strlen(text));
    if (g.trace_len + length >= static_cast<int>(sizeof g.trace))
        return;
    std::memcpy(g.trace + g.trace_len, text, static_cast<std::size_t>(length));
    g.trace_len += length;
    g.trace[g.trace_len] = '\0';
}

void note_cell(int32_t x, int32_t z) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%d,%d ", x, z);
    const int length = static_cast<int>(std::strlen(buf));
    if (g.cells_len + length >= static_cast<int>(sizeof g.cells))
        return;
    std::memcpy(g.cells + g.cells_len, buf, static_cast<std::size_t>(length));
    g.cells_len += length;
    g.cells[g.cells_len] = '\0';
}

void reset() {
    g = {};
    g_slot_count = 0;
    g_machine = nullptr;
    g_worker = nullptr;
    std::memset(g_plots, 0, sizeof g_plots);
}

oa_ref32 remember(void* pointer) {
    const oa_ref32 id = static_cast<oa_ref32>(g_slot_count + 1);
    g_slots[g_slot_count].id = id;
    g_slots[g_slot_count].pointer = pointer;
    ++g_slot_count;
    return id;
}

void* on_record(oa_ref32 slot) {
    for (int i = 0; i < g_slot_count; ++i) {
        if (g_slots[i].id == slot)
            return g_slots[i].pointer;
    }
    return nullptr;
}

int32_t on_veteran(const KingdomsUnit&) {
    ++g.veteran;
    return g.level;
}

void on_visit(const int32_t* position, int32_t reach, walk::AreaQuery* query) {
    if (g.visits < 4) {
        g.adjusts[g.visits] = query->adjust;
        g.modes[g.visits] = query->mode;
    }
    g.reach = reach;
    g.position = position;
    if (query->mode == 0)
        query->found = 4;
    ++g.visits;
}

const map::MapPlot* on_plot(int32_t x, int32_t z) {
    note_cell(x, z);
    ++g.plots;
    if (x < 0 || z < 0 || x >= 4 || z >= 4)
        return nullptr;
    return &g_plots[static_cast<std::size_t>(z * 4 + x)];
}

void on_mark(KingdomsPhaseTimer&, int32_t slot) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "m%d,", slot);
    note(buf);
}

void on_build(KingdomsUnit&) {
    ++g.build;
}

void on_orders(KingdomsUnit&) {
    ++g.orders;
}

void on_send(KingdomsPlayer&) {
    ++g.send;
}

void on_prepare(KingdomsUnit&, int32_t mode) {
    OA_CHECK(mode == 1);
    ++g.prepare;
}

void on_fly(KingdomsUnit&) {
    ++g.fly;
}

uint8_t on_option() {
    ++g.option_calls;
    return g.option;
}

void on_pool(KingdomsPlayerPool&) {
}

int32_t on_key(int32_t key) {
    OA_CHECK(key == 0x198);
    note("key,");
    return g.key;
}

void on_refresh(int32_t value) {
    OA_CHECK(value == 0);
    ++g.refresh;
}

void on_desktop() {
    ++g.desktop;
}

void on_script(void*, int32_t mode) {
    OA_CHECK(mode == 1);
    note("script,");
    ++g.script;
}

void on_sequence(walk::ScriptSequence& sequence) {
    if (g_machine == nullptr)
        note("seq?,");
    else if (&sequence == &g_machine->shift)
        note("shift,");
    else if (&sequence == &g_machine->steady)
        note("steady,");
    else if (&sequence == &g_machine->late)
        note("late,");
    else
        note("seq?,");
}

void on_present(KingdomsUnit&) {
    note("present,");
    ++g.present;
}

walk::MissionWater on_mission(const KingdomsGame&) {
    note("mw,");
    return walk::MissionWater{1, 9};
}

void on_water(int32_t zero, KingdomsUnit&, uint32_t argument, int32_t kind, int32_t tail) {
    note("water,");
    ++g.water;
    g.water_zero = zero;
    g.water_arg = argument;
    g.water_kind = kind;
    g.water_tail = tail;
}

void on_damage(KingdomsUnit&, KingdomsUnit&, float amount, int32_t kind) {
    note("heal,");
    ++g.heal;
    g.damage = amount;
    g.damage_kind = kind;
}

void on_misc(KingdomsUnit&) {
    note("misc,");
}

void on_weap(KingdomsUnit&) {
    note("weap,");
}

void on_aim(KingdomsUnit&) {
    note("aim,");
}

void on_motion(KingdomsUnit&) {
    note("mot,");
}

void on_follow(KingdomsUnit&) {
    note("fol,");
}

uint32_t on_willing(uint8_t seat) {
    OA_CHECK(seat == 4);
    note("will,");
    return 0x101u;
}

uint8_t on_side(const KingdomsPlayerInfo&) {
    note("side,");
    return 2;
}

uint32_t on_side_unit(const KingdomsGame&, uint8_t side) {
    OA_CHECK(side == 2);
    note("id,");
    return 0x10001u;
}

walk::CellPair on_cell(const KingdomsUnitDef&, int16_t, int16_t) {
    note("cell,");
    return walk::CellPair{3, 4};
}

void on_place(
    uint8_t seat,
    uint32_t id,
    int32_t x,
    int32_t y,
    int32_t z,
    int32_t mark_a,
    int32_t mark_b,
    int32_t mark_c,
    int32_t mark_d,
    int32_t mark_e
) {
    note("place,");
    g.place_seat = seat;
    g.place_id = id;
    g.place_x = x;
    g.place_y = y;
    g.place_z = z;
    g.place_marks[0] = mark_a;
    g.place_marks[1] = mark_b;
    g.place_marks[2] = mark_c;
    g.place_marks[3] = mark_d;
    g.place_marks[4] = mark_e;
}

void on_finish(KingdomsUnit&, uint8_t argument) {
    ++g.excluded;
    g.finish_arg = argument;
}

void on_remove(KingdomsUnit&) {
    ++g.remove;
}

KingdomsUnit* on_worker(KingdomsUnit&) {
    return g_worker;
}

void on_open(walk::ScriptSlot&) {
    note("open,");
}

void on_close(walk::ScriptSlot&) {
    note("close,");
}

walk::WalkHooks quiet() {
    walk::WalkHooks hooks{};
    hooks.veteran_step = 0.1f;
    hooks.record_at = on_record;
    hooks.veteran_level = on_veteran;
    hooks.visit_area = on_visit;
    hooks.plot_at = on_plot;
    hooks.phase_mark = on_mark;
    hooks.step_build = on_build;
    hooks.step_orders = on_orders;
    hooks.send_state = on_send;
    hooks.fly_prepare = on_prepare;
    hooks.fly_step = on_fly;
    hooks.match_option = on_option;
    hooks.step_pool = on_pool;
    hooks.key_held = on_key;
    hooks.refresh_ui = on_refresh;
    hooks.show_desktop = on_desktop;
    hooks.step_script = on_script;
    hooks.step_sequence = on_sequence;
    hooks.present_unit = on_present;
    hooks.mission_water = on_mission;
    hooks.water_hit = on_water;
    hooks.apply_damage = on_damage;
    hooks.step_misc = on_misc;
    hooks.prepare_weapons = on_weap;
    hooks.prepare_aim = on_aim;
    hooks.step_motion = on_motion;
    hooks.step_motion_follow = on_follow;
    hooks.god_willing = on_willing;
    hooks.side_byte = on_side;
    hooks.side_unit = on_side_unit;
    hooks.god_cell = on_cell;
    hooks.place_unit = on_place;
    hooks.finish_excluded = on_finish;
    hooks.remove_unit = on_remove;
    hooks.worker_target = on_worker;
    return hooks;
}

void set_countdown(KingdomsUnit& unit, int32_t value) {
    unit.occupy_follow = static_cast<uint32_t>(value);
}

int32_t countdown_of(const KingdomsUnit& unit) {
    return static_cast<int32_t>(unit.occupy_follow);
}

void set_tail(KingdomsUnit& unit, uint8_t argument, uint8_t percent, uint8_t previous) {
    unit.health_extra = 0;
    unit.credit_state = argument;
    unit.place_mark_a = percent;
    unit.place_mark_b = previous;
}

void arm_seat(KingdomsPlayer& player, KingdomsPlayerPool& pool, int status, int index) {
    player.occupied = 1;
    player.status = static_cast<uint8_t>(status);
    player.index = static_cast<uint8_t>(index);
    player.float_object = remember(&pool);
}

void bind_range(
    KingdomsGame& game, KingdomsPlayer& player, KingdomsUnit* begin, KingdomsUnit* end
) {
    player.units_begin = remember(begin);
    player.units_end = remember(end);
    game.unit_array_begin = player.units_begin;
    game.unit_array_end = player.units_end;
}

void check_names() {
    OA_CHECK(walk::not_implemented_routines().empty());
}

void check_notify() {
    struct Watch {
        int object = 0;
        int watched = 0;
        int notified = 0;
        int unlinked = 0;
    };

    Watch kept{};
    kept.object = 1;
    kept.watched = 7;
    const auto tell = [](Watch& order) {
        if (order.object != 0)
            order.notified = 8;
    };
    const auto drop = [](Watch& order) { order.unlinked = 1; };
    oa::sim::unit_events::notify_and_unlink(kept, &Watch::watched, tell, drop);
    OA_CHECK(kept.notified == 8);
    OA_CHECK(kept.unlinked == 1);
    OA_CHECK(kept.watched == 7);

    Watch replaced{};
    replaced.object = 1;
    replaced.watched = 7;
    const auto rewrite = [](Watch& order) {
        order.notified = 8;
        order.watched = 99;
    };
    oa::sim::unit_events::notify_and_unlink(replaced, &Watch::watched, rewrite, drop);
    OA_CHECK(replaced.notified == 8);
    OA_CHECK(replaced.unlinked == 0);
    OA_CHECK(replaced.watched == 99);

    Watch missing{};
    missing.watched = 7;
    oa::sim::unit_events::notify_and_unlink(missing, &Watch::watched, tell, drop);
    OA_CHECK(missing.notified == 0);
    OA_CHECK(missing.unlinked == 1);
}

void check_scale() {
    reset();
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    unit.def = remember(&def);
    const walk::WalkHooks hooks = quiet();
    OA_CHECK(fbits(walk::WalkHooks{}.veteran_step) == 0x3dcccccdu);

    def.special_flags = 0x10u;
    OA_CHECK(dbits(walk::unit_strength_scale(unit, hooks)) == 0x3ff0000000000000ull);
    OA_CHECK(g.veteran == 0);

    def.special_flags = 0;
    unit.level_override = 0.0f;
    g.level = 2;
    OA_CHECK(dbits(walk::unit_strength_scale(unit, hooks)) == 0x3ff3333334000000ull);
    OA_CHECK(g.veteran == 1);

    unit.level_override = std::bit_cast<float>(0x80000000u);
    g.level = 4;
    OA_CHECK(dbits(walk::unit_strength_scale(unit, hooks)) == 0x3ff6666668000000ull);
    OA_CHECK(g.veteran == 2);

    unit.level_override = 0.5f;
    OA_CHECK(dbits(walk::unit_strength_scale(unit, hooks)) == 0x3fe0000000000000ull);
    OA_CHECK(g.veteran == 2);

    unit.level_override = std::bit_cast<float>(0x7fc00000u);
    OA_CHECK(dbits(walk::unit_strength_scale(unit, hooks)) == 0x7ff8000000000000ull);
    OA_CHECK(g.veteran == 2);

    walk::WalkHooks other = hooks;
    other.veteran_step = 0.5f;
    unit.level_override = 0.0f;
    g.level = 2;
    OA_CHECK(dbits(walk::unit_strength_scale(unit, other)) == 0x4000000000000000ull);
}

void check_clear() {
    reset();
    KingdomsGame game{};
    KingdomsUnit units[3]{};
    units[0].flags = 0x410000d0u;
    units[1].flags = 0x10u;
    units[2].flags = 0x01000000u;
    game.unit_array_begin = remember(&units[0]);
    game.unit_array_end = remember(&units[2]);
    OA_CHECK(walk::clear_selected_units(game, quiet()) == 1);
    OA_CHECK(units[0].flags == 0x41000000u);
    OA_CHECK(units[1].flags == 0x10u);
    OA_CHECK(units[2].flags == 0x01000000u);

    game.unit_array_begin = 0;
    game.unit_array_end = 0;
    OA_CHECK(walk::clear_selected_units(game, quiet()) == 0);
    game.unit_array_begin = remember(&units[2]);
    game.unit_array_end = remember(&units[0]);
    OA_CHECK(walk::clear_selected_units(game, quiet()) == 0);
    OA_CHECK(units[0].flags == 0x41000000u);
}

void check_advance() {
    reset();
    KingdomsGame game{};
    KingdomsUnit units[2]{};
    units[0].flags = 0x01000020u;
    units[1].flags = 0x01000020u;
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[1]);
    walk::advance_selection(game, quiet());
    OA_CHECK(units[0].flags == 0x01000030u);
    OA_CHECK(units[1].flags == 0x01000020u);
    OA_CHECK(g.desktop == 1);

    reset();
    units[0].flags = 0x01000030u;
    units[1].flags = 0x01000020u;
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[1]);
    walk::advance_selection(game, quiet());
    OA_CHECK(units[0].flags == 0x01000020u);
    OA_CHECK(units[1].flags == 0x01000030u);
    OA_CHECK(g.desktop == 1);

    reset();
    KingdomsUnit only{};
    only.flags = 0x01000030u;
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &only, &only);
    walk::advance_selection(game, quiet());
    OA_CHECK(only.flags == 0x01000030u);
    OA_CHECK(g.desktop == 1);

    reset();
    units[0].flags = 0x01000000u;
    units[1].flags = 0x01000000u;
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[1]);
    walk::advance_selection(game, quiet());
    OA_CHECK(units[0].flags == 0x01000000u);
    OA_CHECK(g.desktop == 1);

    reset();
    KingdomsUnit carrier{};
    carrier.flags = 0;
    units[0] = {};
    units[1] = {};
    units[0].flags = 0x01000020u;
    units[0].carrier = remember(&carrier);
    units[1].flags = 0x01000020u;
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[1]);
    walk::advance_selection(game, quiet());
    OA_CHECK((units[0].flags & walk_mark) == 0);
    OA_CHECK(units[1].flags == 0x01000030u);

    reset();
    carrier.flags = 0x04000000u;
    units[0] = {};
    units[0].flags = 0x01000020u;
    units[0].carrier = remember(&carrier);
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[0]);
    walk::advance_selection(game, quiet());
    OA_CHECK(units[0].flags == 0x01000030u);

    reset();
    units[0] = {};
    units[1] = {};
    units[0].flags = 0x01000020u;
    units[0].build_remaining = std::bit_cast<float>(0x7fc00000u);
    units[1].flags = 0x01000020u;
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[1]);
    walk::advance_selection(game, quiet());
    OA_CHECK((units[0].flags & walk_mark) == 0);
    OA_CHECK(units[1].flags == 0x01000030u);

    reset();
    units[0] = {};
    units[1] = {};
    units[0].flags = 0x01000020u;
    set_countdown(units[0], 3);
    units[1].flags = 0x01000020u;
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[1]);
    walk::advance_selection(game, quiet());
    OA_CHECK(countdown_of(units[0]) == 3);
    OA_CHECK((units[0].flags & walk_mark) == 0);
    OA_CHECK(units[1].flags == 0x01000030u);
    OA_CHECK(g.desktop == 1);

    reset();
    units[0] = {};
    units[1] = {};
    units[0].flags = 0x01000020u;
    units[1].flags = 0x01000020u;
    game = {};
    game.periodic_seat = 2;
    bind_range(game, game.players[2], &units[1], &units[1]);
    game.players[0].units_begin = remember(&units[0]);
    game.players[0].units_end = game.players[0].units_begin;
    walk::advance_selection(game, quiet());
    OA_CHECK((units[0].flags & walk_mark) == 0);
    OA_CHECK(units[1].flags == 0x01000030u);
    OA_CHECK(g.desktop == 1);
}

void check_flagged() {
    reset();
    KingdomsGame game{};
    KingdomsUnit unit{};
    walk::ScriptMachine machine{};
    walk::ScriptSlot opened{};
    walk::ScriptSlot closing{};
    int script = 1;
    opened.tick = on_open;
    closing.tick = on_close;
    unit.script = remember(&script);
    unit.script_machine = remember(&machine);
    machine.opened = remember(&opened);
    machine.closing_a = remember(&closing);
    unit.flags = 0x010000d0u;
    machine.gate = 0;
    machine.decay = std::bit_cast<float>(0x3d4ccccdu);
    walk::sim_step_flagged_unit(game, unit, quiet());
    OA_CHECK(std::strcmp(g.trace, "script,close,") == 0);
    OA_CHECK(fbits(machine.decay) == 0x3d4ccccdu);
    OA_CHECK((unit.flags & walk_mark) == 0);
    OA_CHECK((unit.flags & walk_extra) != 0);
    OA_CHECK((unit.flags & walk_shutdown) == 0);

    g.trace_len = 0;
    g.trace[0] = '\0';
    machine.gate = 1;
    walk::sim_step_flagged_unit(game, unit, quiet());
    OA_CHECK(std::strcmp(g.trace, "close,") == 0);
    OA_CHECK(fbits(machine.decay) == 0x3ca3d70bu);
    OA_CHECK((unit.flags & walk_shutdown) == 0);

    machine.decay = std::bit_cast<float>(0x3ca3d70au);
    walk::sim_step_flagged_unit(game, unit, quiet());
    OA_CHECK(fbits(machine.decay) == 0);
    OA_CHECK((unit.flags & walk_shutdown) != 0);

    machine.decay = std::bit_cast<float>(0x7fc00000u);
    unit.flags = 0x01000000u;
    walk::sim_step_flagged_unit(game, unit, quiet());
    OA_CHECK(fbits(machine.decay) == 0);
    OA_CHECK((unit.flags & walk_shutdown) != 0);
}

void check_effects() {
    reset();
    KingdomsGame game{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    walk::ScriptMachine machine{};
    unit.def = remember(&def);
    unit.script_machine = remember(&machine);
    unit.flags = 0x01000030u;
    def.max_damage = 200;
    unit.health = 50;
    set_tail(unit, 0, 7, 40);
    game.sim_tick = 0;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(unit.place_mark_a == 25);
    OA_CHECK(unit.place_mark_b == 7);

    unit.health = -1;
    def.max_damage = 100;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(unit.place_mark_a == 100);

    unit.health = -1;
    def.max_damage = 1;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(unit.place_mark_a == 0);

    unit.health = 200;
    def.max_damage = 100;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(unit.place_mark_a == 100);

    game.sim_tick = 1;
    unit.flags = 0x01000030u;
    unit.build_remaining = 0.0f;
    set_countdown(unit, 1);
    unit.attach_extra = 3;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(countdown_of(unit) == 0);
    OA_CHECK((unit.flags & walk_mark) != 0);
    OA_CHECK(unit.attach_extra == 2);

    unit.flags = 0x01000030u;
    set_countdown(unit, 5);
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(countdown_of(unit) == 4);
    OA_CHECK((unit.flags & walk_mark) == 0);

    unit.flags = 0x01001030u;
    set_countdown(unit, 0);
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK((unit.flags & walk_mark) == 0);
    OA_CHECK((unit.flags & walk_hold) != 0);

    unit.flags = 0x01000030u;
    unit.build_remaining = std::bit_cast<float>(0x7fc00000u);
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK((unit.flags & walk_mark) == 0);

    g.excluded = 0;
    unit.flags = 0x01001000u;
    set_tail(unit, 9, 0, 0);
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(g.excluded == 1);
    OA_CHECK(g.finish_arg == 9);
    OA_CHECK(g.water == 0);

    g.key = 1;
    machine.shift.live = 0;
    machine.sequence_count = 7;
    KingdomsAdjust range{};
    range.adjustment = 1.5f;
    range.radius = 20;
    def.show_range = remember(&range);
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(machine.sequence_count == 7);
    OA_CHECK(machine.shift.live == 0);

    g.key = 0;
    machine.shift.live = 1;
    machine.sequence_count = 5;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(machine.sequence_count == 0);
    OA_CHECK(machine.shift.live == 0);

    g.key = 1;
    machine.shift.live = 1;
    machine.sequence_count = 1;
    range.radius = 10;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(machine.sequence_count == 0);

    g.key = 1;
    machine.shift.live = 1;
    machine.sequence_count = 1;
    range.radius = 20;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(machine.sequence_count == 13);
}

void check_effect_order() {
    reset();
    KingdomsGame game{};
    KingdomsUnit unit{};
    KingdomsUnitDef own{};
    KingdomsUnitDef spawned[2]{};
    KingdomsPlayerInfo info{};
    walk::ScriptMachine machine{};
    walk::ScriptSlot opened{};
    walk::ScriptSlot closing{};
    KingdomsAdjust range{};
    int script = 1;
    g_machine = &machine;
    opened.tick = on_open;
    closing.tick = on_close;
    KingdomsPlayer& seat = game.players[0];
    KingdomsPlayerPool pool{};
    arm_seat(seat, pool, 1, 0);
    seat.player_info = remember(&info);
    unit.seat = remember(&seat);
    unit.seat_byte = 4;
    unit.def = remember(&own);
    unit.script = remember(&script);
    unit.script_machine = remember(&machine);
    unit.motion = 1;
    unit.flags = 0x01000030u;
    unit.health = 50;
    unit.pos_y = 5 << 16;
    own.max_damage = 200;
    own.heal_time = 3.0f;
    own.special_flags = 0x8u;
    own.show_range = remember(&range);
    range.adjustment = 1.5f;
    range.radius = 20;
    machine.opened = remember(&opened);
    machine.closing_a = remember(&closing);
    machine.closing_b = remember(&closing);
    machine.closing_c = remember(&closing);
    machine.closing_d = remember(&closing);
    machine.steady.live = 1;
    machine.late.live = 1;
    machine.shift.live = 1;
    machine.sequence_count = 1;
    spawned[1].footprint_x = 9;
    spawned[1].footprint_z = 2;
    game.unit_defs = remember(spawned);
    game.sim_tick = 0;
    game.sea_level = 5;
    game.phase_timer.phase_marks = 1;
    g.key = 1;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(
        std::strcmp(
            g.trace,
            "m1,script,m26,present,m1,open,close,close,close,close,steady,late,key,shift,m37,"
            "mw,water,heal,misc,m1,weap,aim,m32,mot,fol,m38,will,side,id,cell,place,"
        ) == 0
    );
    OA_CHECK(fbits(g.damage) == 0x3f4ccccbu);
    OA_CHECK(g.damage_kind == 0);
    OA_CHECK(g.water_zero == 0);
    OA_CHECK(g.water_tail == 0);
    OA_CHECK(g.water_kind == 13);
    OA_CHECK(g.water_arg == 9);
    OA_CHECK(g.place_seat == 4);
    OA_CHECK(g.place_id == 0x10001u);
    OA_CHECK(g.place_x == 4194304);
    OA_CHECK(g.place_y == 0);
    OA_CHECK(g.place_z == 5242880);
    OA_CHECK(g.place_marks[0] == 1);
    OA_CHECK(g.place_marks[1] == 1);
    OA_CHECK(g.place_marks[2] == 0);
    OA_CHECK(g.place_marks[3] == 0);
    OA_CHECK(g.place_marks[4] == 1);
    OA_CHECK(machine.sequence_count == 13);
    OA_CHECK(unit.place_mark_a == 25);
}

void check_water_heal() {
    reset();
    KingdomsGame game{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    walk::ScriptMachine machine{};
    KingdomsPlayerPool pool{};
    KingdomsPlayer& seat = game.players[0];
    arm_seat(seat, pool, 1, 0);
    unit.seat = remember(&seat);
    unit.def = remember(&def);
    unit.script_machine = remember(&machine);
    unit.flags = 0x01000000u;
    unit.health = 10;
    def.max_damage = 100;
    def.heal_time = 3.0f;
    def.trait_flags = 0x1000u;
    game.sim_tick = 0;
    game.sea_level = 5;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(g.water == 0);
    OA_CHECK(g.heal == 1);
    OA_CHECK(fbits(g.damage) == 0x3f4ccccbu);
    OA_CHECK(g.damage_kind == 0);

    g.heal = 0;
    def.trait_flags = 0;
    unit.pos_y = 6 << 16;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(g.water == 0);
    OA_CHECK(g.heal == 1);

    unit.pos_y = 5 << 16;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(g.water == 1);
    OA_CHECK(g.water_kind == 13);
    OA_CHECK(g.water_zero == 0);
    OA_CHECK(g.water_tail == 0);
    OA_CHECK(g.water_arg == 9);

    g.heal = 0;
    game.sim_tick = 1;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(g.heal == 0);

    game.sim_tick = 8;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(g.heal == 1);

    g.heal = 0;
    game.sim_tick = 30;
    walk::sim_apply_unit_effects(game, unit, quiet());
    OA_CHECK(g.heal == 0);
    OA_CHECK(g.water == 2);
}

void check_walk() {
    struct Rig {
        KingdomsGame game{};
        KingdomsUnit unit{};
        KingdomsUnitDef def{};
        walk::ScriptMachine machine{};
        KingdomsPlayerPool pool{};
    };

    Rig rig;
    const auto start = [&](uint32_t flags, float build, int status) {
        reset();
        rig.game = {};
        rig.unit = {};
        rig.def = {};
        rig.machine = {};
        rig.pool = {};
        arm_seat(rig.game.players[0], rig.pool, status, 0);
        rig.unit.flags = flags;
        rig.unit.build_remaining = build;
        rig.unit.def = remember(&rig.def);
        rig.unit.script_machine = remember(&rig.machine);
        bind_range(rig.game, rig.game.players[0], &rig.unit, &rig.unit);
        rig.game.sim_tick = 1;
        rig.def.special_flags = 0x10u;
        rig.def.max_damage = 100;
    };

    start(0x01000000u, 0.0f, 1);
    rig.def.special_flags = 0;
    g.level = 1;
    rig.unit.attack_scale = 2.0f;
    rig.unit.armor_scale = 4.0f;
    rig.unit.attack_work = 9.0f;
    rig.unit.armor_work = 9.0f;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(fbits(rig.unit.attack_work) == 0x400ccccdu);
    OA_CHECK(fbits(rig.unit.armor_work) == 0x408ccccdu);
    OA_CHECK(g.veteran == 1);
    OA_CHECK(g.build == 1);
    OA_CHECK(g.orders == 1);
    OA_CHECK(rig.game.alive_count == 1);
    OA_CHECK(g.option_calls == 2);

    start(0x01000000u, 0.0f, 1);
    rig.def.special_flags = 0;
    rig.def.adjust_armor.radius = 3;
    rig.def.adjust_attack.radius = 3;
    rig.def.adjust_joy.radius = 3;
    rig.game.sim_tick = 30;
    rig.unit.pos_x = 123;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(g.visits == 4);
    OA_CHECK(g.adjusts[0] == &rig.def.adjust_armor);
    OA_CHECK(g.adjusts[1] == &rig.def.adjust_attack);
    OA_CHECK(g.adjusts[2] == &rig.def.adjust_joy);
    OA_CHECK(g.adjusts[3] == &rig.def.adjust_joy);
    OA_CHECK(g.modes[0] == 0);
    OA_CHECK(g.modes[3] == 1);
    OA_CHECK(g.reach == 196608);
    OA_CHECK(g.position == &rig.unit.pos_x);

    start(0x01000000u, 0.0f, 1);
    rig.def.adjust_armor.radius = 3;
    rig.def.adjust_attack.radius = 3;
    rig.def.adjust_joy.radius = 3;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(g.visits == 2);

    start(0x01000000u, 0.0f, 1);
    rig.def.mogrium_income = 30.0f;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(fbits(rig.pool.level) == 0x3f7ffffeu);
    OA_CHECK(dbits(rig.pool.total) == 0x3fefffffca501acbull);
    OA_CHECK(fbits(rig.pool.produced) == 0x3f7ffffeu);
    OA_CHECK(fbits(rig.pool.cap) == 0x3f800000u);
    OA_CHECK(g.plots == 0);

    start(0x01000000u, 0.0f, 1);
    rig.def.mogrium_storage = 5.0f;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(fbits(rig.pool.cap) == 0x40a00000u);
    OA_CHECK(fbits(rig.pool.ratio) == 0x3f800000u);

    start(0x01000000u, 0.0f, 1);
    rig.pool.level = std::bit_cast<float>(0x3e800000u);
    rig.pool.gate = 1.0f;
    rig.def.mogrium_income = 30.0f;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(fbits(rig.pool.level) == 0x3e800000u);
    OA_CHECK(dbits(rig.pool.total) == 0);

    start(0x01000000u, 0.0f, 1);
    rig.pool.gate = std::bit_cast<float>(0x7fc00000u);
    rig.def.mogrium_income = 6.0f;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(fbits(rig.pool.level) == 0x3e4ccccbu);
    OA_CHECK(dbits(rig.pool.total) == 0x3fc999996ea67bd6ull);

    start(0x01000000u, 0.0f, 1);
    KingdomsUnit target{};
    KingdomsUnitDef target_def{};
    target.def = remember(&target_def);
    target_def.build_rate = 3.0f;
    target_def.build_cost = 5.0f;
    rig.def.worker_time = 2.0f;
    rig.unit.activity = 0x08u;
    g_worker = &target;
    rig.pool.level = std::bit_cast<float>(0x3e800000u);
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(fbits(rig.pool.ratio) == 0x3e800001u);
    OA_CHECK(fbits(rig.pool.level) == 0x3e800000u);
    OA_CHECK(dbits(rig.pool.total) == 0);

    start(0x01000000u, 0.0f, 1);
    KingdomsFeature feature{};
    feature.sacred_site = 2.0f;
    feature.footprint_x = 1;
    feature.footprint_z = 1;
    rig.game.feature_defs = remember(&feature);
    rig.game.map_tiles_x = 4;
    rig.game.feature_def_count = 0;
    rig.def.capability_flags = 0x80000000u;
    rig.def.mogrium_income = 4.0f;
    rig.def.mogrium_storage = 5.0f;
    rig.unit.footprint_x = 1;
    rig.unit.footprint_z = 1;
    rig.unit.cell[0] = 1;
    rig.unit.cell[1] = 0;
    g_plots[0].feature = 0;
    g_plots[1].feature = 0xfffe;
    g_plots[1].back_x = 1;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(std::strcmp(g.cells, "1,0 ") == 0);
    OA_CHECK(fbits(rig.pool.level) == 0x3e888888u);
    OA_CHECK(dbits(rig.pool.total) == 0x3fd11110f46efd39ull);
    OA_CHECK(fbits(rig.pool.cap) == 0x40a00000u);

    start(0x01000000u, 0.0f, 1);
    feature = {};
    feature.sacred_site = 2.0f;
    feature.footprint_x = 1;
    feature.footprint_z = 1;
    rig.game.feature_defs = remember(&feature);
    rig.game.feature_def_count = 0;
    rig.def.capability_flags = 0x80000000u;
    rig.def.mogrium_income = 4.0f;
    rig.def.mogrium_storage = 5.0f;
    rig.unit.footprint_x = 1;
    rig.unit.footprint_z = 1;
    g_plots[0].feature = 0;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(std::strcmp(g.cells, "0,0 ") == 0);
    OA_CHECK(fbits(rig.pool.level) == 0);
    OA_CHECK(fbits(rig.pool.cap) == 0x40a00000u);

    start(0x01000000u, 0.0f, 1);
    rig.game.feature_defs = remember(&feature);
    rig.def.capability_flags = 0x80000000u;
    rig.def.mogrium_income = 4.0f;
    rig.unit.footprint_x = 1;
    rig.unit.footprint_z = 1;
    g_plots[0].feature = 0xfffd;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(fbits(rig.pool.level) == 0);
    OA_CHECK(g.plots == 1);

    start(0x01000000u, 0.0f, 1);
    feature.footprint_x = 3;
    feature.footprint_z = 1;
    feature.sacred_site = 2.0f;
    rig.game.feature_defs = remember(&feature);
    rig.game.feature_def_count = 1;
    rig.def.capability_flags = 0x80000000u;
    rig.def.mogrium_income = 4.0f;
    rig.unit.footprint_x = 2;
    rig.unit.footprint_z = 1;
    g_plots[0].feature = 0;
    g_plots[1].feature = 0;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(std::strcmp(g.cells, "0,0 1,0 ") == 0);
    OA_CHECK(fbits(rig.pool.level) == 0);

    start(0x01000000u, 0.0f, 1);
    rig.def.capability_flags = 0x80000000u;
    rig.def.mogrium_income = 4.0f;
    rig.def.mogrium_storage = 5.0f;
    rig.unit.footprint_x = 0;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(g.plots == 0);
    OA_CHECK(fbits(rig.pool.level) == 0);
    OA_CHECK(fbits(rig.pool.cap) == 0x40a00000u);

    start(0x31001010u, 1.0f, 1);
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(g.remove == 1);
    OA_CHECK(g.present == 0);
    OA_CHECK(g.build == 0);
    OA_CHECK(rig.game.alive_count == 1);

    start(0x11001010u, 1.0f, 1);
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(g.remove == 0);
    OA_CHECK(g.present == 0);
    OA_CHECK(g.build == 0);
    OA_CHECK((rig.unit.flags & walk_mark) == 0);
    OA_CHECK(rig.game.alive_count == 1);

    start(0x11000000u, 1.0f, 1);
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(g.build == 1);
    OA_CHECK(g.present == 1);
    OA_CHECK(g.orders == 1);
    OA_CHECK((rig.unit.flags & walk_dying) == 0);
    OA_CHECK((rig.unit.flags & walk_alive) != 0);

    start(0x01000000u, 1.0f, 3);
    rig.def.trait_flags = 0x800u;
    rig.unit.stage = static_cast<int8_t>(11);
    rig.game.send_enable = 0x01u;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(g.build == 1);
    OA_CHECK(g.orders == 0);
    OA_CHECK(g.send == 0);
    OA_CHECK(g.prepare == 1);
    OA_CHECK(g.fly == 1);
    OA_CHECK(static_cast<uint8_t>(rig.unit.stage) == 11);

    start(0x01000000u, 1.0f, 2);
    rig.game.send_enable = 0x01u;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(g.orders == 1);
    OA_CHECK(g.send == 1);

    start(0x01000000u, 1.0f, 1);
    g.option = 1;
    rig.game.map_tiles_x = 3;
    rig.game.map_tiles_y = 5;
    walk::sim_step_units_and_send_state(rig.game, quiet());
    OA_CHECK(rig.game.alive_count == 1);
    OA_CHECK(rig.unit.flags == 0x01000000u);
    OA_CHECK(g.option_calls == 2);

    reset();
    KingdomsGame game{};
    KingdomsPlayerPool empty_pool{};
    arm_seat(game.players[0], empty_pool, 1, 0);
    empty_pool.cap = std::bit_cast<float>(0x40e00000u);
    game.sim_tick = 1;
    walk::sim_step_units_and_send_state(game, quiet());
    OA_CHECK(fbits(empty_pool.cap) == 0x3f800000u);
    OA_CHECK(fbits(empty_pool.ratio) == 0x3f800000u);
    OA_CHECK(g.build == 0);

    reset();
    KingdomsUnit skipped{};
    KingdomsUnit walked{};
    KingdomsUnitDef def{};
    walk::ScriptMachine machine{};
    KingdomsPlayerPool pool_skip{};
    KingdomsPlayerPool pool_walk{};
    game = {};
    game.players[10].occupied = 1;
    game.players[10].status = 1;
    game.players[10].index = 0;
    arm_seat(game.players[0], pool_skip, 1, 10);
    pool_skip.cap = std::bit_cast<float>(0x40e00000u);
    def.special_flags = 0x10u;
    def.max_damage = 100;
    const oa_ref32 def_id = remember(&def);
    const oa_ref32 machine_id = remember(&machine);
    skipped.flags = 0x01000000u;
    skipped.build_remaining = 1.0f;
    skipped.def = def_id;
    skipped.script_machine = machine_id;
    bind_range(game, game.players[0], &skipped, &skipped);
    arm_seat(game.players[9], pool_walk, 1, 9);
    pool_walk.cap = std::bit_cast<float>(0x40800000u);
    walked.flags = 0x01000000u;
    walked.build_remaining = 1.0f;
    walked.def = def_id;
    walked.script_machine = machine_id;
    bind_range(game, game.players[9], &walked, &walked);
    game.sim_tick = 1;
    walk::sim_step_units_and_send_state(game, quiet());
    OA_CHECK(g.build == 1);
    OA_CHECK(game.alive_count == 1);
    OA_CHECK(fbits(pool_skip.cap) == 0x40e00000u);
    OA_CHECK(fbits(pool_walk.cap) == 0x3f800000u);

    reset();
    KingdomsUnit flyers[4]{};
    const uint8_t saved[4] = {11, 11, 0, 0x80};
    const int8_t tracks[4] = {0, -1, 0, 1};
    game = {};
    arm_seat(game.players[0], pool_walk, 1, 0);
    def = {};
    def.trait_flags = 0x800u;
    def.special_flags = 0x10u;
    def.max_damage = 100;
    const oa_ref32 flyer_def = remember(&def);
    const oa_ref32 flyer_machine = remember(&machine);
    for (int i = 0; i < 4; ++i) {
        flyers[i].flags = 0x01000000u;
        flyers[i].build_remaining = 1.0f;
        flyers[i].def = flyer_def;
        flyers[i].script_machine = flyer_machine;
        flyers[i].stage = static_cast<int8_t>(saved[i]);
        flyers[i].track_count = tracks[i];
    }
    bind_range(game, game.players[0], &flyers[0], &flyers[3]);
    game.sim_tick = 1;
    walk::sim_step_units_and_send_state(game, quiet());
    OA_CHECK(static_cast<uint8_t>(flyers[0].stage) == 8);
    OA_CHECK(static_cast<uint8_t>(flyers[1].stage) == 24);
    OA_CHECK(static_cast<uint8_t>(flyers[2].stage) == 0);
    OA_CHECK(static_cast<uint8_t>(flyers[3].stage) == 0);
    OA_CHECK(g.prepare == 4);
    OA_CHECK(g.fly == 4);

    reset();
    game = {};
    game.refresh_gate = 0x01u;
    game.refresh_timer = 1;
    walk::sim_step_units_and_send_state(game, quiet());
    OA_CHECK(game.refresh_timer == 90);
    OA_CHECK(g.desktop == 1);
    OA_CHECK(g.refresh == 1);

    reset();
    game = {};
    game.refresh_gate = 0x01u;
    game.refresh_timer = 2;
    walk::sim_step_units_and_send_state(game, quiet());
    OA_CHECK(game.refresh_timer == 1);
    OA_CHECK(g.desktop == 0);
    OA_CHECK(g.refresh == 0);

    reset();
    game = {};
    game.refresh_gate = 0x01u;
    game.refresh_timer = 2;
    g.key = 1;
    walk::sim_step_units_and_send_state(game, quiet());
    OA_CHECK(game.refresh_timer == 2);
    OA_CHECK(g.desktop == 0);
    OA_CHECK(g.refresh == 0);
}

} // namespace

void check_player_walk() {
    check_names();
    check_notify();
    check_scale();
    check_clear();
    check_advance();
    check_flagged();
    check_effects();
    check_effect_order();
    check_water_heal();
    check_walk();
}
