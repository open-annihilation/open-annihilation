// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Order text and the checks an order makes on a unit.

#include "oa/kingdoms/sim/orders/order_text.hpp"

#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::orders::MissionTypeName;
using oa::kingdoms::sim::orders::OrderPoint;
using oa::kingdoms::sim::orders::OrderTextHooks;
using oa::kingdoms::sim::orders::UnitCallbackNode;
using oa::kingdoms::sim::orders::build_list_has_type;
using oa::kingdoms::sim::orders::carried_cargo_size;
using oa::kingdoms::sim::orders::carrier_may_lift;
using oa::kingdoms::sim::orders::lookup_mission_type_id;
using oa::kingdoms::sim::orders::notify_unit_callbacks;
using oa::kingdoms::sim::orders::order_text_hooks;
using oa::kingdoms::sim::orders::order_text_not_implemented;
using oa::kingdoms::sim::orders::set_standing_fire_order;
using oa::kingdoms::sim::orders::sim_parse_order_text;
using oa::kingdoms::sim::orders::transport_can_load;
using oa::kingdoms::sim::orders::unfinished_build_target;

namespace {

constexpr uint32_t alive = 0x01000000u;
constexpr uint32_t select_held = 0x20u;
constexpr uint32_t cloaked = 0x200u;

struct ChooseRec {
    uint8_t command = 0;
    int32_t other = 0;
    int32_t trailing = 0;
    bool has_pos = false;
    int32_t x = 0;
    int32_t y = 0;
    int32_t z = 0;
};

struct IssueRec {
    uint8_t script_id = 0;
    char name[32] = {};
    uintptr_t w[8] = {};
    bool has_p = false;
    int32_t px = 0;
    int32_t py = 0;
    int32_t pz = 0;
    bool has_q = false;
    int32_t qx = 0;
    int32_t qy = 0;
    int32_t qz = 0;
};

ChooseRec chooses[8];
int choose_n = 0;
IssueRec issues[8];
int issue_n = 0;
char last_name[32] = {};
uint8_t choose_id = 5;
uint8_t named_id = 4;
uint16_t type_of_arm = 9;
int carry_n = 0;
int32_t carry_id = 0;
int32_t carry_kind = 0;
int32_t carry_extra = 0;
int32_t carry_mark = 0;
int callback_n = 0;
int32_t callback_codes[4] = {};
void* callback_targets[4] = {};
int child_count = 0;
unsigned pointer_mask = 0;

void reset_hooks() {
    choose_n = 0;
    issue_n = 0;
    last_name[0] = '\0';
    choose_id = 5;
    named_id = 4;
    type_of_arm = 9;
    carry_n = 0;
    callback_n = 0;
    child_count = 0;
    pointer_mask = 0;
    order_text_hooks = {};
    order_text_hooks.choose_order_script = [](uint8_t command,
                                              KingdomsUnit&,
                                              int32_t other,
                                              const OrderPoint* position,
                                              int32_t trailing) {
        last_name[0] = '\0';
        if (choose_n < 8) {
            ChooseRec& rec = chooses[choose_n++];
            rec.command = command;
            rec.other = other;
            rec.trailing = trailing;
            rec.has_pos = position != nullptr;
            if (position != nullptr) {
                rec.x = position->x;
                rec.y = position->y;
                rec.z = position->z;
            }
        }
        return choose_id;
    };
    order_text_hooks.find_named_script = [](const char* name) {
        std::snprintf(last_name, sizeof last_name, "%s", name);
        return named_id;
    };
    order_text_hooks.issue_order = [](uint8_t script_id,
                                      int32_t mode,
                                      KingdomsUnit&,
                                      uintptr_t w0,
                                      uintptr_t w1,
                                      uintptr_t w2,
                                      uintptr_t w3,
                                      uintptr_t w4,
                                      uintptr_t w5,
                                      uintptr_t w6,
                                      uintptr_t w7) {
        OA_CHECK(mode == 1);
        if (issue_n >= 8)
            return;
        IssueRec& rec = issues[issue_n++];
        rec.script_id = script_id;
        std::snprintf(rec.name, sizeof rec.name, "%s", last_name);
        rec.w[0] = w0;
        rec.w[1] = w1;
        rec.w[2] = w2;
        rec.w[3] = w3;
        rec.w[4] = w4;
        rec.w[5] = w5;
        rec.w[6] = w6;
        rec.w[7] = w7;
        auto take =
            [&](unsigned bit, uintptr_t word, bool& has, int32_t& x, int32_t& y, int32_t& z) {
                if ((pointer_mask & bit) == 0 || word == 0)
                    return;
                const OrderPoint* point = reinterpret_cast<const OrderPoint*>(word);
                has = true;
                x = point->x;
                y = point->y;
                z = point->z;
            };
        take(1u << 1, w1, rec.has_p, rec.px, rec.py, rec.pz);
        take(1u << 6, w6, rec.has_p, rec.px, rec.py, rec.pz);
        take(1u << 7, w7, rec.has_q, rec.qx, rec.qy, rec.qz);
    };
    order_text_hooks.find_unit_type_id = [](const char* name) {
        return std::strcmp(name, "ARM") == 0 ? type_of_arm : static_cast<uint16_t>(0);
    };
    order_text_hooks.send_carry_link =
        [](KingdomsUnit&, int32_t type_id, int32_t kind, int32_t extra, int32_t mark) {
            ++carry_n;
            carry_id = type_id;
            carry_kind = kind;
            carry_extra = extra;
            carry_mark = mark;
        };
    order_text_hooks.notify_unit_callback = [](void* target, int32_t code) {
        if (callback_n < 4) {
            callback_targets[callback_n] = target;
            callback_codes[callback_n] = code;
            ++callback_n;
        }
    };
    order_text_hooks.count_carried_children = [](const KingdomsUnit&) { return child_count; };
}

void parse_line(
    KingdomsUnit& unit,
    KingdomsUnitDef& def,
    const char* text,
    int32_t scale = 1,
    std::span<const int16_t> builds = {},
    std::span<const MissionTypeName> names = {},
    std::span<const int32_t> ids = {}
) {
    sim_parse_order_text(unit, def, builds, text, names, ids, scale);
}

#ifndef _WIN32
void expect_abort(const char* text, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
        }
        _exit(1);
    }
    close(pipe_fds[1]);
    char got[160] = {};
    const ssize_t n = read(pipe_fds[0], got, sizeof got - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(n > 0);
    OA_CHECK(std::strcmp(got, text) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

void check_names() {
    std::printf("not implemented %zu\n", order_text_not_implemented.size());
    OA_CHECK(order_text_not_implemented.empty());
}

void check_lookup() {
    const MissionTypeName rows[] = {
        {"first", "alt"},
        {"zed", nullptr},
        {"arm", "ARM"},
        {"pri", "x"},
    };
    const int32_t ids[] = {4, 3, 8, 0};
    const int32_t next_ids[] = {0, 5};
    const MissionTypeName skip_rows[] = {{"x", nullptr}, {"x", nullptr}};
    OA_CHECK(lookup_mission_type_id("Zed", rows, ids, 4, 0) == 3);
    OA_CHECK(lookup_mission_type_id("Arm", rows, ids, 4, 0) == 8);
    OA_CHECK(lookup_mission_type_id("ALT", rows, ids, 4, 0) == 4);
    OA_CHECK(lookup_mission_type_id("missing", rows, ids, 4, 0) == 0);
    OA_CHECK(lookup_mission_type_id("first", rows, ids, 4, 4) == 0);
    OA_CHECK(lookup_mission_type_id("zed", rows, ids, 4, 4) == 3);
    OA_CHECK(lookup_mission_type_id("nope", rows, ids, 4, 99) == 0);
    OA_CHECK(lookup_mission_type_id("first", rows, ids, 0, 0) == 0);
    OA_CHECK(lookup_mission_type_id("first", rows, ids, -1, 0) == 0);
    OA_CHECK(lookup_mission_type_id("x", skip_rows, next_ids, 2, 0) == 5);
    OA_CHECK(lookup_mission_type_id(nullptr, rows, ids, 4, 0) == 0);
}

void check_build_list() {
    KingdomsUnitDef def{};
    const int16_t ids[] = {1, 9, 1};
    def.build_list_a = 0;
    OA_CHECK(build_list_has_type(def, ids, 1) == 0);
    def.build_list_a = 0xffffffffu;
    OA_CHECK(build_list_has_type(def, ids, 1) == 0);
    def.build_list_a = 3;
    OA_CHECK(build_list_has_type(def, ids, 9) == 1);
    OA_CHECK(build_list_has_type(def, ids, 0x10001) == 1);
    OA_CHECK(build_list_has_type(def, ids, 4) == 0);
    def.build_list_a = 1;
    OA_CHECK(build_list_has_type(def, std::span<const int16_t>(ids + 2, 1), 1) == 1);
}

void check_fire_order() {
    set_standing_fire_order(nullptr, 2);
    KingdomsUnit dead{};
    dead.flags = 0x290000u;
    set_standing_fire_order(&dead, 2);
    OA_CHECK(dead.flags == 0x290000u);
    KingdomsUnit unit{};
    unit.flags = 0xffffffffu;
    set_standing_fire_order(&unit, 2);
    OA_CHECK(unit.flags == 0xffe9ffffu);
    unit.flags = 0xffffffffu;
    set_standing_fire_order(&unit, 1);
    OA_CHECK(unit.flags == 0xffd8ffffu);
    unit.flags = 0xffffffffu;
    set_standing_fire_order(&unit, 0);
    OA_CHECK(unit.flags == 0xffc0ffffu);
    unit.flags = alive;
    set_standing_fire_order(&unit, 2);
    OA_CHECK(unit.flags == 0x01290000u);
    unit.flags = alive;
    set_standing_fire_order(&unit, 1);
    OA_CHECK(unit.flags == 0x01180000u);
    unit.flags = alive;
    set_standing_fire_order(&unit, 3);
    OA_CHECK(unit.flags == alive);
}

KingdomsUnitDef passing_def() {
    KingdomsUnitDef def{};
    def.capability_flags = 0x400u;
    def.max_damage = 2;
    def.max_water_depth = 0;
    return def;
}

void check_lift() {
    KingdomsUnit carrier{};
    KingdomsUnit target{};
    KingdomsUnitDef carrier_def = passing_def();
    KingdomsUnitDef target_def = passing_def();
    KingdomsPlayer carrier_seat{};
    KingdomsPlayer target_seat{};
    target.flags = alive | 1u;
    target.build_remaining = 0.0f;
    target.health = 1;
    target_seat.index = 0;
    carrier_seat.allied[0] = 1;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 0
        ) == 1
    );
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, nullptr, &target_def, &target_seat, 0
        ) == 0
    );
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &carrier, &target_def, &target_seat, 0
        ) == 0
    );
    target.flags = 1u;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 0
        ) == 0
    );
    target.flags = alive | 1u | 0x1000u;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 0
        ) == 0
    );
    target.flags = alive | 1u;
    target.build_remaining = 1.0f;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 0
        ) == 0
    );
    target.build_remaining = -0.0f;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 0
        ) == 1
    );
    target.build_remaining = std::bit_cast<float>(0x7fc00000u);
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 0
        ) == 1
    );
    target.build_remaining = 0.0f;
    carrier_def.capability_flags = 0;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 0
        ) == 0
    );
    carrier_def.capability_flags = 0x400u;
    target.health = 2;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 0
        ) == 0
    );
    target.health = 1;
    target.flags = alive | 2u;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 0
        ) == 0
    );
    target.flags = alive | 1u;
    carrier_seat.allied[0] = 0;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 0
        ) == 0
    );
    carrier_seat.allied[0] = 1;
    target_seat.index = 11;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 0
        ) == 0
    );
    target_seat.index = 0;
    carrier_def.trait_flags = 0x800u;
    target_def.extent_or_model = 0;
    target.pos_y = 0;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 5
        ) == 0
    );
    target_def.extent_or_model = 5 << 16;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 5
        ) == 1
    );
    carrier_def.trait_flags = 0x800u | 0x200000u;
    target_def.extent_or_model = 0;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 5
        ) == 1
    );
    carrier_def.trait_flags = 0;
    carrier_def.max_water_depth = 0;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 5
        ) == 0
    );
    target_def.extent_or_model = 5 << 16;
    OA_CHECK(
        carrier_may_lift(
            carrier, carrier_def, carrier_seat, &target, &target_def, &target_seat, 5
        ) == 1
    );
}

void check_unfinished() {
    KingdomsUnit unit{};
    KingdomsUnit target{};
    KingdomsUnitDef def{};
    KingdomsPlayer seat{};
    unit.motion = 1;
    def.trait_flags = 0x100u;
    target.flags = alive;
    target.build_remaining = 1.0f;
    target.type_index = 9;
    const int16_t ids[] = {9};
    def.build_list_a = 1;
    OA_CHECK(unfinished_build_target(unit, def, seat, &target, &seat, ids) == 1);
    OA_CHECK(unfinished_build_target(unit, def, seat, &unit, &seat, ids) == 0);
    target.build_remaining = 0.0f;
    OA_CHECK(unfinished_build_target(unit, def, seat, &target, &seat, ids) == 0);
    target.build_remaining = -0.0f;
    OA_CHECK(unfinished_build_target(unit, def, seat, &target, &seat, ids) == 0);
    target.build_remaining = std::bit_cast<float>(0x7fc00000u);
    OA_CHECK(unfinished_build_target(unit, def, seat, &target, &seat, ids) == 0);
    target.build_remaining = 1.0f;
    target.flags = alive | 0x1000u;
    OA_CHECK(unfinished_build_target(unit, def, seat, &target, &seat, ids) == 0);
    target.flags = alive;
    KingdomsPlayer other{};
    OA_CHECK(unfinished_build_target(unit, def, seat, &target, &other, ids) == 0);
    def.trait_flags = 0;
    OA_CHECK(unfinished_build_target(unit, def, seat, &target, &seat, ids) == 0);
    def.trait_flags = 0x100u;
    unit.motion = 0;
    OA_CHECK(unfinished_build_target(unit, def, seat, &target, &seat, ids) == 0);
    unit.motion = 1;
    def.capability_flags = 0x2000000u;
    OA_CHECK(unfinished_build_target(unit, def, seat, &target, &seat, ids) == 1);
    target.type_index = 4;
    OA_CHECK(unfinished_build_target(unit, def, seat, &target, &seat, ids) == 0);
    def.capability_flags = 0;
    OA_CHECK(unfinished_build_target(unit, def, seat, &target, &seat, ids) == 1);
}

void check_cargo() {
    KingdomsUnit units[5]{};
    KingdomsUnitDef defs[1]{};
    defs[0].transported_size = 5;
    units[1].slot_index = 1;
    units[1].chain = 2;
    units[2].carrier = 1;
    units[2].def = 0;
    units[2].chain_next = 3;
    units[3].carrier = 9;
    units[3].def = 0;
    units[3].chain_next = 4;
    units[4].carrier = 1;
    units[4].def = 0;
    defs[0].transported_size = 5;
    units[4].chain_next = 0;
    OA_CHECK(carried_cargo_size(units[1], units, defs) == 10);
    units[4].chain_next = 0;
    units[2].chain_next = 0;
    defs[0].transported_size = 7;
    OA_CHECK(carried_cargo_size(units[1], units, defs) == 7);
    units[1].chain = 0;
    OA_CHECK(carried_cargo_size(units[1], units, defs) == 0);
}

void ready_transport(
    KingdomsUnit& transport,
    KingdomsUnitDef& transport_def,
    KingdomsPlayer& seat,
    KingdomsUnit& cargo,
    KingdomsUnitDef& cargo_def
) {
    transport.flags = alive | 1u;
    transport.build_remaining = 0.0f;
    transport.activity = 0;
    cargo.flags = alive | 1u;
    cargo.build_remaining = 0.0f;
    cargo.activity = 0;
    cargo.motion = 1;
    cargo.pos_y = 1;
    seat.occupied = 1;
    seat.status = 1;
    transport_def.capability_flags = 0x200u;
    transport_def.transport_size = 2;
    transport_def.transport_capacity = 2;
    transport_def.transport_size_capacity = 4;
    cargo_def.transported_size = 1;
    cargo_def.min_water_depth = -1;
    cargo_def.extent_or_model = 0;
    child_count = 0;
}

void check_transport() {
    KingdomsUnit transport{};
    KingdomsUnit cargo{};
    KingdomsUnitDef transport_def{};
    KingdomsUnitDef cargo_def{};
    KingdomsPlayer seat{};
    KingdomsUnit units[1]{};
    KingdomsUnitDef defs[1]{};
    ready_transport(transport, transport_def, seat, cargo, cargo_def);
    OA_CHECK(
        transport_can_load(
            transport, transport_def, seat, &cargo, &cargo_def, &seat, units, defs, 0
        ) == 1
    );
    cargo.build_remaining = std::bit_cast<float>(0x7fc00000u);
    OA_CHECK(
        transport_can_load(
            transport, transport_def, seat, &cargo, &cargo_def, &seat, units, defs, 0
        ) == 1
    );
    cargo.build_remaining = 1.0f;
    OA_CHECK(
        transport_can_load(
            transport, transport_def, seat, &cargo, &cargo_def, &seat, units, defs, 0
        ) == 0
    );
    cargo.build_remaining = 0.0f;
    transport.activity = 0x10u;
    OA_CHECK(
        transport_can_load(
            transport, transport_def, seat, &cargo, &cargo_def, &seat, units, defs, 0
        ) == 0
    );
    transport.activity = 0;
    seat.status = 3;
    OA_CHECK(
        transport_can_load(
            transport, transport_def, seat, &cargo, &cargo_def, &seat, units, defs, 0
        ) == 0
    );
    seat.status = 2;
    OA_CHECK(
        transport_can_load(
            transport, transport_def, seat, &cargo, &cargo_def, &seat, units, defs, 0
        ) == 1
    );
    cargo_def.trait_flags = 0x800u;
    OA_CHECK(
        transport_can_load(
            transport, transport_def, seat, &cargo, &cargo_def, &seat, units, defs, 0
        ) == 0
    );
    cargo_def.trait_flags = 0;
    cargo_def.min_water_depth = 0;
    OA_CHECK(
        transport_can_load(
            transport, transport_def, seat, &cargo, &cargo_def, &seat, units, defs, 0
        ) == 0
    );
    transport_def.trait_flags = 0x800u;
    OA_CHECK(
        transport_can_load(
            transport, transport_def, seat, &cargo, &cargo_def, &seat, units, defs, 0
        ) == 1
    );
    transport_def.trait_flags = 0;
    cargo_def.min_water_depth = -1;
    cargo.pos_y = 0;
    cargo_def.extent_or_model = static_cast<int32_t>(0xffffffffu);
    OA_CHECK(
        transport_can_load(
            transport, transport_def, seat, &cargo, &cargo_def, &seat, units, defs, 0
        ) == 0
    );
    cargo.pos_y = 1;
    cargo_def.extent_or_model = 0;
    child_count = 2;
    OA_CHECK(
        transport_can_load(
            transport, transport_def, seat, &cargo, &cargo_def, &seat, units, defs, 0
        ) == 0
    );
    child_count = 0;
    cargo_def.transported_size = 5;
    OA_CHECK(
        transport_can_load(
            transport, transport_def, seat, &cargo, &cargo_def, &seat, units, defs, 0
        ) == 0
    );
    cargo_def.transported_size = 1;
    cargo.flags = alive | 2u;
    OA_CHECK(
        transport_can_load(
            transport, transport_def, seat, &cargo, &cargo_def, &seat, units, defs, 0
        ) == 0
    );
}

void check_callbacks() {
    int a = 0;
    int b = 0;
    UnitCallbackNode second{nullptr, &b};
    UnitCallbackNode skipped{&second, nullptr};
    UnitCallbackNode first{&skipped, &a};
    notify_unit_callbacks(&first, 6);
    OA_CHECK(callback_n == 2);
    OA_CHECK(callback_targets[0] == &a);
    OA_CHECK(callback_targets[1] == &b);
    OA_CHECK(callback_codes[0] == 6);
    OA_CHECK(callback_codes[1] == 6);
    notify_unit_callbacks(nullptr, 1);
    OA_CHECK(callback_n == 2);
}

void expect_move(int index, int32_t x, int32_t z, uintptr_t attack) {
    OA_CHECK(chooses[index].command == 2);
    OA_CHECK(chooses[index].has_pos);
    OA_CHECK(chooses[index].x == x);
    OA_CHECK(chooses[index].y == 0);
    OA_CHECK(chooses[index].z == z);
    OA_CHECK(chooses[index].trailing == 0);
    OA_CHECK(issues[index].script_id == 5);
    OA_CHECK(issues[index].w[3] == attack);
}

void check_parse() {
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    unit.flags = alive | select_held;
    unit.motion = 1;
    parse_line(unit, def, "");
    OA_CHECK(issue_n == 0);
    OA_CHECK(unit.flags == (alive | select_held));
    parse_line(unit, def, "o 1 2");
    OA_CHECK(issue_n == 0);
    OA_CHECK(unit.flags == (alive | select_held | 0x90000u));
    unit.flags = alive | select_held;
    parse_line(unit, def, "o 1 3");
    OA_CHECK(unit.flags == (0x01180000u | select_held));
    unit.flags = alive | select_held;
    parse_line(unit, def, "o 3 1");
    OA_CHECK(unit.flags == (alive | select_held));
    unit.flags = alive | select_held;
    parse_line(unit, def, "m 1 2");
    OA_CHECK(choose_n == 1);
    OA_CHECK(issue_n == 2);
    expect_move(0, 65536, 131072, 0);
    OA_CHECK(std::strcmp(issues[1].name, "MAKESELECTABLE") == 0);
    OA_CHECK((unit.flags & select_held) == 0);
    reset_hooks();
    order_text_hooks.choose_order_script =
        [](uint8_t, KingdomsUnit&, int32_t, const OrderPoint*, int32_t) {
            return static_cast<uint8_t>(0);
        };
    unit.flags = alive | select_held;
    parse_line(unit, def, "m 1 2");
    OA_CHECK(issue_n == 0);
    OA_CHECK((unit.flags & select_held) != 0);
    reset_hooks();
    unit.flags = alive | select_held;
    parse_line(unit, def, "ma 1 2");
    OA_CHECK(issues[0].w[3] == static_cast<uintptr_t>(static_cast<intptr_t>(-1)));
    OA_CHECK(chooses[0].y == 0);
    reset_hooks();
    unit.flags = alive | select_held;
    parse_line(unit, def, "m 1 2", 65536);
    OA_CHECK(chooses[0].x == 0);
    OA_CHECK(chooses[0].z == 0);
    reset_hooks();
    unit.flags = alive | select_held;
    parse_line(unit, def, "M 1 0", -1);
    OA_CHECK(chooses[0].x == -65536);
    OA_CHECK(chooses[0].z == 0);
    reset_hooks();
    unit.flags = alive | select_held;
    parse_line(unit, def, " m 1 2");
    OA_CHECK(choose_n == 1);
    reset_hooks();
    unit.flags = alive | select_held;
    parse_line(unit, def, "\tm 1 2");
    OA_CHECK(choose_n == 1);
    reset_hooks();
    parse_line(unit, def, "\rm 1 2");
    OA_CHECK(choose_n == 1);
    reset_hooks();
    parse_line(unit, def, "m 1 2,,m 3 4");
    OA_CHECK(choose_n == 2);
    OA_CHECK(chooses[1].x == 196608);
    reset_hooks();
    unit.flags = alive | select_held;
    parse_line(unit, def, "p 1 2 2", 3);
    OA_CHECK(chooses[0].command == 9);
    OA_CHECK(chooses[0].x == 196608);
    OA_CHECK(issues[0].w[2] == 60u);
    OA_CHECK(issue_n == 1);
    OA_CHECK((unit.flags & select_held) == 0);
    reset_hooks();
    unit.flags = alive | select_held;
    parse_line(unit, def, "a 1 2");
    OA_CHECK(chooses[0].command == 3);
    OA_CHECK(issue_n == 1);
    OA_CHECK((unit.flags & select_held) == 0);
    reset_hooks();
    unit.flags = alive | select_held;
    parse_line(unit, def, "a ARM");
    OA_CHECK(issue_n == 2);
    OA_CHECK(std::strcmp(issues[0].name, "ATTACKUTYPE") == 0);
    OA_CHECK(issues[0].w[2] == 9u);
    OA_CHECK(std::strcmp(issues[1].name, "MAKESELECTABLE") == 0);
    reset_hooks();
    const MissionTypeName names[] = {{"scout", nullptr}};
    const int32_t ids[] = {12};
    type_of_arm = 0;
    unit.flags = alive | select_held;
    parse_line(unit, def, "a scout", 1, {}, names, ids);
    OA_CHECK(chooses[0].command == 3);
    OA_CHECK(chooses[0].other == 12);
    OA_CHECK(issues[0].w[0] == 12u);
    OA_CHECK(issue_n == 2);
    reset_hooks();
    type_of_arm = 9;
    unit.flags = alive | select_held;
    const int16_t builds[] = {9};
    def.build_list_a = 1;
    pointer_mask = 1u << 1;
    parse_line(unit, def, "b ARM 9 1 2", 1, builds);
    OA_CHECK(std::strcmp(issues[0].name, "MOBILEBUILD") == 0);
    OA_CHECK(issues[0].w[2] == 9u);
    OA_CHECK(issues[0].w[3] == 1u);
    OA_CHECK(issues[0].has_p);
    OA_CHECK(issues[0].px == 65536);
    OA_CHECK(issues[0].pz == 131072);
    OA_CHECK(issue_n == 2);
    reset_hooks();
    def.trait_flags = 0x800u;
    pointer_mask = 1u << 1;
    parse_line(unit, def, "b ARM 3 1 2", 1, builds);
    OA_CHECK(std::strcmp(issues[0].name, "VTOL_MobileBuild") == 0);
    OA_CHECK(issues[0].w[3] == 1u);
    reset_hooks();
    def.trait_flags = 0;
    unit.motion = 0;
    parse_line(unit, def, "b ARM 9", 1, builds);
    OA_CHECK(std::strcmp(issues[0].name, "BUILDINGBUILD") == 0);
    OA_CHECK(issues[0].w[2] == 9u);
    OA_CHECK(issues[0].w[3] == 9u);
    reset_hooks();
    unit.motion = 0;
    parse_line(unit, def, "b ARM", 1, builds);
    OA_CHECK(issues[0].w[3] == 1u);
    reset_hooks();
    unit.motion = 1;
    def.build_list_a = 0;
    parse_line(unit, def, "b ARM 9 1 2", 1, builds);
    OA_CHECK(issue_n == 0);
    reset_hooks();
    unit.flags = alive | select_held;
    parse_line(unit, def, "bw 4");
    OA_CHECK(issue_n == 1);
    OA_CHECK(std::strcmp(issues[0].name, "BUILDWEAPON") == 0);
    OA_CHECK(issues[0].w[2] == 0u);
    OA_CHECK(issues[0].w[3] == 4u);
    OA_CHECK((unit.flags & select_held) != 0);
    reset_hooks();
    parse_line(unit, def, "b1 4");
    OA_CHECK(issues[0].w[2] == 0u);
    reset_hooks();
    parse_line(unit, def, "b2 4");
    OA_CHECK(issues[0].w[2] == 1u);
    reset_hooks();
    parse_line(unit, def, "b3 4");
    OA_CHECK(issues[0].w[2] == 2u);
    reset_hooks();
    parse_line(unit, def, "b4 4");
    OA_CHECK(issue_n == 0);
    reset_hooks();
    parse_line(unit, def, "bw ");
    OA_CHECK(issues[0].w[3] == 1u);
    reset_hooks();
    unit.flags = alive | select_held;
    parse_line(unit, def, "w 2 3", 4);
    OA_CHECK(std::strcmp(issues[0].name, "WAIT") == 0);
    OA_CHECK(issues[0].w[2] == 60u);
    OA_CHECK(issues[0].w[3] == 12u);
    OA_CHECK(issue_n == 2);
    reset_hooks();
    parse_line(unit, def, "w 2");
    OA_CHECK(issues[0].w[2] == 60u);
    OA_CHECK(issues[0].w[3] == 0u);
    reset_hooks();
    parse_line(unit, def, "wa");
    OA_CHECK(std::strcmp(issues[0].name, "WAITFORATTACK") == 0);
    OA_CHECK(issues[0].w[0] == reinterpret_cast<uintptr_t>(&unit));
    reset_hooks();
    parse_line(unit, def, "wa scout", 1, {}, names, ids);
    OA_CHECK(issues[0].w[0] == 12u);
    reset_hooks();
    parse_line(unit, def, "wa missing", 1, {}, names, ids);
    OA_CHECK(issue_n == 0);
    reset_hooks();
    unit.flags = alive | select_held;
    parse_line(unit, def, "d");
    OA_CHECK(issue_n == 1);
    OA_CHECK(std::strcmp(issues[0].name, "SELFDESTRUCTFG") == 0);
    OA_CHECK(issues[0].w[2] == 1u);
    OA_CHECK((unit.flags & select_held) == 0);
    reset_hooks();
    named_id = 0;
    unit.flags = alive | select_held;
    parse_line(unit, def, "d");
    OA_CHECK(issue_n == 1);
    OA_CHECK(issues[0].script_id == 0);
    OA_CHECK((unit.flags & select_held) == 0);
    reset_hooks();
    unit.flags = alive | select_held;
    parse_line(unit, def, "s");
    OA_CHECK(issue_n == 1);
    OA_CHECK(std::strcmp(issues[0].name, "MAKESELECTABLE") == 0);
    reset_hooks();
    unit.flags = alive | select_held;
    parse_line(unit, def, "i scout", 1, {}, names, ids);
    OA_CHECK(carry_n == 1);
    OA_CHECK(carry_id == 12);
    OA_CHECK(carry_kind == -1);
    OA_CHECK(carry_extra == 0);
    OA_CHECK(carry_mark == 1);
    OA_CHECK(issue_n == 0);
    OA_CHECK((unit.flags & select_held) != 0);
    reset_hooks();
    parse_line(unit, def, "v 1.5");
    OA_CHECK(unit.level_override == 1.5f);
    reset_hooks();
    unit.flags = alive | select_held;
    parse_line(unit, def, "r 1 2");
    OA_CHECK(chooses[0].command == 12);
    OA_CHECK(chooses[0].trailing == 1);
    OA_CHECK(chooses[0].x == 65536);
    OA_CHECK(chooses[0].z == 131072);
    OA_CHECK(issue_n == 2);
    reset_hooks();
    pointer_mask = (1u << 6) | (1u << 7);
    unit.flags = alive | select_held;
    parse_line(unit, def, "r 1 2 3 4");
    OA_CHECK(chooses[0].trailing == 0);
    OA_CHECK(!chooses[0].has_pos);
    OA_CHECK(issues[0].w[5] == 1u);
    OA_CHECK(issues[0].px == 65536);
    OA_CHECK(issues[0].pz == 131072);
    OA_CHECK(issues[0].qx == 196608);
    OA_CHECK(issues[0].qz == 262144);
    reset_hooks();
    def.cloak_cost = 1.0f;
    unit.flags = alive | select_held;
    parse_line(unit, def, "c");
    OA_CHECK((unit.flags & cloaked) != 0);
    OA_CHECK(issue_n == 0);
    OA_CHECK((unit.flags & select_held) != 0);
    reset_hooks();
    def.cloak_cost = 0.0f;
    unit.flags = alive;
    parse_line(unit, def, "c");
    OA_CHECK((unit.flags & cloaked) == 0);
    def.cloak_cost = std::bit_cast<float>(0x7fc00000u);
    parse_line(unit, def, "c");
    OA_CHECK((unit.flags & cloaked) == 0);
    reset_hooks();
    def.cloak_cost = 1.0f;
    unit.flags = alive | select_held;
    parse_line(unit, def, "c,m 1 2");
    OA_CHECK((unit.flags & cloaked) != 0);
    OA_CHECK(issue_n == 2);
    reset_hooks();
    parse_line(unit, def, "e 1");
    OA_CHECK(issue_n == 0);
    parse_line(unit, def, "x 1");
    OA_CHECK(issue_n == 0);
    reset_hooks();
    char long_token[280];
    std::memset(long_token, 'm', 256);
    std::memcpy(long_token + 256, ",v 2.5", 7);
    unit.level_override = 0.0f;
    parse_line(unit, def, long_token);
    OA_CHECK(unit.level_override == 2.5f);
    OA_CHECK(issue_n == 0);
    reset_hooks();
    char fit[256];
    fit[0] = 'v';
    fit[1] = ' ';
    fit[2] = '2';
    std::memset(fit + 3, 'x', 252);
    fit[255] = '\0';
    unit.level_override = 0.0f;
    parse_line(unit, def, fit);
    OA_CHECK(unit.level_override == 2.0f);
    reset_hooks();
    parse_line(unit, def, "u 1 2");
    OA_CHECK(chooses[0].command == 5);
    OA_CHECK(chooses[0].y == 0);
    reset_hooks();
    parse_line(unit, def, "g scout", 1, {}, names, ids);
    OA_CHECK(chooses[0].command == 7);
    OA_CHECK(chooses[0].other == 12);
    OA_CHECK(issues[0].w[0] == 12u);
}

#ifndef _WIN32
void abort_build_list() {
    KingdomsUnitDef def{};
    def.build_list_a = 1;
    (void)build_list_has_type(def, {}, 1);
}

void abort_callback() {
    order_text_hooks = {};
    int target = 0;
    UnitCallbackNode node{nullptr, &target};
    notify_unit_callbacks(&node, 1);
}

void abort_chain() {
    KingdomsUnit units[1]{};
    units[0].chain = 4;
    (void)carried_cargo_size(units[0], units, {});
}

void abort_count() {
    order_text_hooks = {};
    KingdomsUnit transport{};
    KingdomsUnit cargo{};
    KingdomsUnitDef transport_def{};
    KingdomsUnitDef cargo_def{};
    KingdomsPlayer seat{};
    transport.flags = alive | 1u;
    cargo.flags = alive | 1u;
    cargo.motion = 1;
    cargo.pos_y = 1;
    seat.occupied = 1;
    seat.status = 1;
    transport_def.capability_flags = 0x200u;
    transport_def.transport_size = 2;
    transport_def.transport_capacity = 2;
    transport_def.transport_size_capacity = 4;
    cargo_def.transported_size = 1;
    cargo_def.min_water_depth = -1;
    (void)transport_can_load(transport, transport_def, seat, &cargo, &cargo_def, &seat, {}, {}, 0);
}
#endif

} // namespace

int main() {
    check_names();
    check_lookup();
    check_build_list();
    check_fire_order();
    check_lift();
    check_unfinished();
    check_cargo();
    reset_hooks();
    check_transport();
    check_callbacks();
    reset_hooks();
    check_parse();
#ifndef _WIN32
    expect_abort("bad index: build list\n", abort_build_list);
    expect_abort("missing call: unit callback\n", abort_callback);
    expect_abort("bad index: carried units\n", abort_chain);
    expect_abort("missing call: count carried children\n", abort_count);
#endif
    return oa::test::check_exit_status();
}
