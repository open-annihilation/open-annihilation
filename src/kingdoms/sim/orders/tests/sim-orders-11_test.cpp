// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Follow, landing, pickup, and the landing-pad query.

#include "oa/kingdoms/sim/orders/landing_orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
namespace orders = oa::kingdoms::sim::orders;

constexpr uint32_t k_self = 0x1000;
constexpr uint32_t k_cargo = 0x2000;
constexpr uint32_t k_child = 0x2100;
constexpr uint32_t k_seat = 0x10;
constexpr uint32_t k_other_seat = 0x11;
constexpr uint32_t k_node = 0x50;
constexpr uint32_t k_window = 0x8000;
constexpr int32_t k_alive = 0x01000000;
constexpr int32_t k_structure = 0x02000000;
constexpr int32_t k_airbase = 0x04000000;
constexpr int32_t k_withheld = 0x1000;
constexpr int32_t k_ready = 0x20;
constexpr int32_t k_load = 0x80;
constexpr uint16_t k_arrival_bit = 0x10;
constexpr int32_t k_can_fly = 0x800;
constexpr int32_t k_builder_trait = 0x100;
constexpr int32_t k_can_transport = 0x200;
constexpr int32_t k_builder_cap = 0x400;
constexpr int32_t k_far = 0x08000000;
constexpr uint32_t k_stride = 0x138;

struct Fix {
    KingdomsGame* game = nullptr;
    KingdomsUnit self{};
    KingdomsUnit cargo{};
    KingdomsUnit child{};
    KingdomsUnitDef self_def{};
    KingdomsUnitDef cargo_def{};
    KingdomsUnitDef child_def{};
    KingdomsPlayer seat{};
    KingdomsPlayer other_seat{};
    KingdomsUnit window[65]{};
    int window_n = 0;
    orders::LandingOrder order{};
    orders::LandingStores stores{};
    orders::LandingHooks hooks{};
    orders::LandingNode node{};
    const char* reject = nullptr;
    const char* last_name = nullptr;
    int drafts = 0;
    orders::LandingDraft draft{};
    int parks = 0;
    orders::ParkDraft park{};
    int wait_n = 0;
    int32_t wait_delay[8]{};
    uint32_t flags_at_wait[8]{};
    int radius_n = 0;
    int32_t radii[6]{};
    orders::LandingPos goal_at{};
    int goals = 0;
    uint32_t seek_target = 0;
    int spans = 0;
    int32_t span_mode[4]{};
    int32_t span_flag[4]{};
    orders::LandingPos slot{};
    bool span_missing = false;
    int minstd_n = 0;
    int32_t minstd_bound[16]{};
    int minstd_set = 0;
    int minstd_i = 0;
    int32_t minstd_value[16]{};
    bool minstd_last = false;
    int chats = 0;
    const char* chat = nullptr;
    int flights = 0;
    int32_t flight_a = -1;
    int32_t flight_b = -1;
    int weapons = 0;
    int32_t weapon_code = -1;
    int prepares = 0;
    int releases = 0;
    int drops = 0;
    int32_t drop_value = -1;
    uint32_t chosen = 0;
    int queues = 0;
    int32_t queue_args[4]{};
    int visits = 0;
    int32_t visit_sight = 0;
    uint8_t visit_mark = 0;
    int visit_push = 0;
    uint32_t visit_refs[8]{};
    KingdomsUnit* script_self = nullptr;
    KingdomsUnit* script_picked = nullptr;
    int32_t script_command = 0;
    const char* script_text = "A";
    bool script_null = false;
    int carries = 0;
    uint32_t carry_cargo = 0;
    uint32_t carry_transport = 0;
    int32_t carry_args[3]{};
    int positions = 0;
    uint32_t position_unit = 0;
    orders::LandingPos position{};
    int cob = 0;
    const char* cob_name = nullptr;
    int32_t cob_code = 0;
    orders::LandingPos cob_at{};
    int effects = 0;
    uint32_t effect_ref[2]{};
    orders::LandingPos effect_at[2]{};
    int cells = 0;
    uint32_t cell_def = 0;
    uint16_t cell_slot = 0;
    uint32_t cell_packed = 0;
    int32_t cell_flag[4]{};
    int cell_answer[2]{0, 0};
    int children_n = 0;
    int32_t child_counts[2]{0, 0};
    int rebinds = 0;
    uint32_t rebind_chain = 0;
    bool rebind_contract = true;
    int headings = 0;
    uint32_t heading_value = 0;
    orders::LandingPos heading_from{};
    orders::LandingPos heading_to{};
    int queries = 0;
    int32_t query_count = 0;
    const char* query_name = nullptr;
    uint32_t query_script = 0;
    int32_t query_pads[4]{-1, -1, -1, -1};
    int misses = 0;
    int32_t miss_piece = 0;
    int miss_answer = 1;
    int motions = 0;
    int32_t motion_value = 0;
    int carry_checks = 0;
    int carry_answer = 1;
    orders::LandingOrder foreign{};

    Fix() {
        game = new KingdomsGame{};
        game->sim_tick = 1000;
        game->altitude_limit = 50;
        game->screen_div_x = 0;
        game->screen_div_y = 0;
        game->sea_level = 0;
        game->fx_mindspin = 0x31;
        game->fx_transswirl = 0x32;
        self.flags = k_alive;
        self.motion = 1;
        self.seat = k_seat;
        self.heading = 0x10;
        self.script = 0x77;
        self_def.trait_flags = k_can_fly;
        self_def.capability_flags = k_can_transport;
        self_def.transport_distance = 0x10;
        self_def.max_velocity = 1;
        self_def.sight_distance = 3;
        cargo.flags = k_alive;
        cargo.def = 0x90;
        cargo.slot_index = 4;
        child.flags = k_alive;
        seat.index = 0;
        seat.allied[0] = 1;
        other_seat.index = 1;
        node.script_id = 1;
        node.owner_ref = k_self;
        wire();
    }

    ~Fix() { delete game; }

    void wire();

    void set_stage(KingdomsUnit& unit, int8_t stage) { unit.stage = stage; }

    void set_occupy(KingdomsUnit& unit, uint32_t value) { unit.occupy_follow = value; }

    void set_held(int32_t value) { std::memcpy(self.block_after_sight, &value, sizeof value); }

    int follow(uint32_t events = 0) {
        return orders::sim_order_vtol_follow(self, order, events, *game, stores, hooks);
    }

    int landing(uint32_t events = 0) {
        return orders::sim_order_vtol_landing(self, order, events, *game, stores, hooks);
    }

    int pickup(uint32_t events = 0) {
        return orders::sim_order_vtol_pickup(self, order, events, *game, stores, hooks);
    }

    int query(int32_t piece) { return orders::sim_query_landing_pad(self, piece, hooks); }

    void arm_landing() {
        order.carried_ref = k_cargo;
        cargo.flags = k_alive;
        cargo.carrier = 0;
        cargo.node_list = k_node;
        cargo.pos_y = 1;
        node.script_id = 1;
        node.owner_ref = k_self;
        carry_answer = 1;
        self.motion = 1;
        self_def.trait_flags = k_can_fly;
        self_def.transport_distance = 0x10;
    }

    void arm_pickup() {
        self_def.capability_flags = k_can_transport;
        self_def.trait_flags = k_can_fly;
        self.motion = 1;
        self.chain = k_cargo;
        cargo.flags = k_alive;
        order.carried_ref = k_cargo;
    }

    int live_pieces() const {
        int count = 0;
        for (int i = 0; i < 8; ++i)
            count += stores.piece_live[i] ? 1 : 0;
        return count;
    }
};

Fix* active = nullptr;

uint32_t ref_of(const KingdomsUnit& unit) {
    if (&unit == &active->self)
        return k_self;
    if (&unit == &active->cargo)
        return k_cargo;
    if (&unit == &active->child)
        return k_child;
    for (int i = 0; i < active->window_n; ++i) {
        if (&unit == &active->window[i])
            return k_window + static_cast<uint32_t>(i) * k_stride;
    }
    return 0;
}

KingdomsUnit* unit_at(uint32_t ref) {
    if (ref == k_self)
        return &active->self;
    if (ref == k_cargo)
        return &active->cargo;
    if (ref == k_child)
        return &active->child;
    if (ref >= k_window) {
        const uint32_t off = ref - k_window;
        if (off % k_stride == 0) {
            const uint32_t index = off / k_stride;
            if (index < static_cast<uint32_t>(active->window_n))
                return &active->window[index];
        }
    }
    return nullptr;
}

const KingdomsUnitDef* definition_of(const KingdomsUnit& unit) {
    if (&unit == &active->self)
        return &active->self_def;
    if (&unit == &active->child)
        return &active->child_def;
    return &active->cargo_def;
}

KingdomsPlayer* player_at(uint32_t ref) {
    if (ref == k_seat)
        return &active->seat;
    if (ref == k_other_seat)
        return &active->other_seat;
    return nullptr;
}

void Fix::wire() {
    active = this;
    hooks.ref_of = ref_of;
    hooks.unit_at = unit_at;
    hooks.definition_of = definition_of;
    hooks.player_at = player_at;
    hooks.heading_between = [](const orders::LandingPos& from, const orders::LandingPos& to) {
        active->heading_from = from;
        active->heading_to = to;
        ++active->headings;
        return active->heading_value;
    };
    hooks.script_id_of = [](const char* name) {
        active->last_name = name;
        if (active->reject != nullptr && std::strcmp(name, active->reject) == 0)
            return static_cast<uint8_t>(0);
        return static_cast<uint8_t>(1);
    };
    hooks.build_order = [](orders::LandingOrder& piece, const orders::LandingDraft& draft) {
        active->draft = draft;
        ++active->drafts;
        if (&piece == &active->foreign)
            return static_cast<orders::LandingOrder*>(nullptr);
        piece.script_id = draft.script_id;
        piece.subject_ref = draft.subject;
        piece.approach = draft.approach;
        piece.hover = draft.hover;
        piece.span = draft.span;
        return &piece;
    };
    hooks.queue_order = [](KingdomsUnit&, orders::LandingOrder&) {};
    hooks.drop_piece = [](orders::LandingOrder&) {};
    hooks.wait_order = [](orders::LandingOrder& order, int32_t delay) {
        if (active->wait_n < 8) {
            active->wait_delay[active->wait_n] = delay;
            active->flags_at_wait[active->wait_n] = order.flags;
            ++active->wait_n;
        }
        order.flags |= 1u;
        order.ready_at = active->game->sim_tick + static_cast<uint32_t>(delay);
    };
    hooks.init_goal_at_point =
        [](orders::AirGoal& goal, orders::LandingOrder&, const orders::LandingPos& position) {
            active->goal_at = position;
            ++active->goals;
            return &goal;
        };
    hooks.init_goal_seek = [](orders::AirGoal& goal, orders::LandingOrder&, uint32_t target) {
        active->seek_target = target;
        return &goal;
    };
    hooks.set_arrival = [](orders::AirGoal* goal, int32_t radius) {
        if (active->radius_n < 6)
            active->radii[active->radius_n++] = radius;
        if (goal != nullptr) {
            goal->flags = static_cast<uint16_t>(goal->flags | k_arrival_bit);
            goal->arrive_radius = static_cast<int16_t>(radius);
        }
    };
    hooks.replace_goal = [](orders::LandingOrder&, orders::AirGoal*) {};
    hooks.within_span = [](int32_t mode, int32_t flag, KingdomsUnit&) {
        if (active->spans < 4) {
            active->span_mode[active->spans] = mode;
            active->span_flag[active->spans] = flag;
        }
        ++active->spans;
        if (mode == 3)
            return 0;
        return 0;
    };
    hooks.span_point = [](orders::LandingPos& out, int32_t, int32_t, KingdomsUnit&) {
        if (active->span_missing)
            return static_cast<orders::LandingPos*>(nullptr);
        out = active->slot;
        return &out;
    };
    hooks.minstd = [](int32_t bound) {
        if (active->minstd_n < 16)
            active->minstd_bound[active->minstd_n++] = bound;
        int32_t value = 0;
        if (active->minstd_i < active->minstd_set)
            value = active->minstd_value[active->minstd_i++];
        else if (active->minstd_last && bound > 0)
            value = bound - 1;
        return value;
    };
    hooks.release_formation = [](KingdomsUnit&) { ++active->releases; };
    hooks.drop_order_pieces = [](KingdomsUnit&, int32_t value) {
        ++active->drops;
        active->drop_value = value;
    };
    hooks.prepare_piece = [](KingdomsUnit&, orders::LandingOrder&) { ++active->prepares; };
    hooks.begin_flight = [](KingdomsUnit&, orders::LandingOrder&, int32_t third, int32_t fourth) {
        ++active->flights;
        active->flight_a = third;
        active->flight_b = fourth;
    };
    hooks.signal_weapons = [](KingdomsUnit&, int32_t code) {
        ++active->weapons;
        active->weapon_code = code;
    };
    hooks.chosen_subject = [](KingdomsUnit&) { return active->chosen; };
    hooks.queue_chosen =
        [](KingdomsUnit&, uint32_t, int32_t third, int32_t fourth, int32_t fifth, int32_t sixth) {
            ++active->queues;
            active->queue_args[0] = third;
            active->queue_args[1] = fourth;
            active->queue_args[2] = fifth;
            active->queue_args[3] = sixth;
            return 1;
        };
    hooks.visit_area = [](KingdomsUnit&,
                          KingdomsPlayer&,
                          const orders::LandingPos&,
                          int32_t sight,
                          uint8_t mark,
                          void (*sink)(void*, uint32_t),
                          void* context) {
        ++active->visits;
        active->visit_sight = sight;
        active->visit_mark = mark;
        for (int i = 0; i < active->visit_push; ++i)
            sink(context, active->visit_refs[i]);
    };
    hooks.choose_script =
        [](char*, int32_t command, KingdomsUnit& self, KingdomsUnit& picked, int32_t, int32_t) {
            active->script_command = command;
            active->script_self = &self;
            active->script_picked = &picked;
            if (active->script_null)
                return static_cast<const char*>(nullptr);
            return active->script_text;
        };
    hooks.node_at = [](uint32_t) { return static_cast<const orders::LandingNode*>(&active->node); };
    hooks.motion_word = [](uint32_t) {
        ++active->motions;
        return active->motion_value;
    };
    hooks.can_carry = [](KingdomsUnit&, KingdomsUnit&) {
        ++active->carry_checks;
        return active->carry_answer;
    };
    hooks.send_chat = [](KingdomsUnit&, const char* name) {
        ++active->chats;
        active->chat = name;
    };
    hooks.rebind_subject = [](orders::LandingOrder& order, uint32_t chain) {
        ++active->rebinds;
        active->rebind_chain = chain;
        if (!active->rebind_contract)
            return;
        KingdomsUnit* held = unit_at(chain);
        const bool bad =
            held == nullptr || (held->flags & k_alive) == 0 || (held->flags & k_withheld) != 0;
        if (bad) {
            order.carried_ref = 0;
            order.link_back = 0;
            return;
        }
        order.carried_ref = chain;
        order.link_back = held->callback_list;
        held->callback_list =
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&order.subject_ref));
    };
    hooks.test_cells =
        [](uint32_t def, uint16_t slot, uint32_t packed, int32_t flag_a, int32_t flag_b) {
            const int n = active->cells;
            if (n < 2) {
                active->cell_def = def;
                active->cell_slot = slot;
                active->cell_packed = packed;
                active->cell_flag[n * 2] = flag_a;
                active->cell_flag[n * 2 + 1] = flag_b;
            }
            ++active->cells;
            if (n < 2)
                return active->cell_answer[n];
            return 0;
        };
    hooks.signal_cob = [](const char* name, int32_t code, const orders::LandingPos& position) {
        ++active->cob;
        active->cob_name = name;
        active->cob_code = code;
        active->cob_at = position;
    };
    hooks.spawn_effect = [](const orders::LandingPos& position, uint32_t effect) {
        if (active->effects < 2) {
            active->effect_at[active->effects] = position;
            active->effect_ref[active->effects] = effect;
        }
        ++active->effects;
    };
    hooks.send_position = [](uint32_t unit, const orders::LandingPos& position) {
        ++active->positions;
        active->position_unit = unit;
        active->position = position;
    };
    hooks.send_carry_link =
        [](uint32_t cargo_ref, uint32_t transport, int32_t third, int32_t fourth, int32_t fifth) {
            ++active->carries;
            active->carry_cargo = cargo_ref;
            active->carry_transport = transport;
            active->carry_args[0] = third;
            active->carry_args[1] = fourth;
            active->carry_args[2] = fifth;
            KingdomsUnit* cargo = unit_at(cargo_ref);
            if (cargo != nullptr)
                cargo->carrier = transport;
        };
    hooks.count_children = [](KingdomsUnit&) {
        const int n = active->children_n;
        ++active->children_n;
        if (n < 2)
            return active->child_counts[n];
        return 0;
    };
    hooks.build_park = [](const orders::ParkDraft& draft) {
        active->park = draft;
        ++active->parks;
    };
    hooks.chain_misses_mark = [](KingdomsUnit&, int32_t piece) {
        ++active->misses;
        active->miss_piece = piece;
        return active->miss_answer;
    };
    hooks.query_pads = [](uint32_t script, const char* name, int32_t* pads, int32_t count) {
        ++active->queries;
        active->query_script = script;
        active->query_name = name;
        active->query_count = count;
        for (int i = 0; i < count && i < 4; ++i)
            pads[i] = active->query_pads[i];
    };
}

#ifndef _WIN32
void expect_abort(Fix& fix, const char* name, void (*body)(Fix&)) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            active = &fix;
            body(fix);
        }
        _exit(0);
    }
    close(pipe_fds[1]);
    char text[256] = {};
    const ssize_t got = read(pipe_fds[0], text, sizeof text - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[160];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(got > 0);
    OA_CHECK(std::strcmp(text, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

void pull_on(Fix& fix) {
    fix.set_held(fix.game->altitude_limit);
}

void test_map_clamp() {
    Fix fix;
    pull_on(fix);
    constexpr uint32_t div = 0x1c0u;
    constexpr int32_t high = static_cast<int32_t>((div + 0xff40u) << 16);
    fix.game->screen_div_y = static_cast<int32_t>(div);
    fix.self.pos_x = 0x00c00000 - 1;
    fix.self.pos_y = 9;
    fix.self.pos_z = high + 1;
    fix.heading_value = 0x1234;
    OA_CHECK(fix.follow() == 2);
    OA_CHECK(fix.heading_from.x == 0x00c00000 - 1);
    OA_CHECK(fix.heading_to.x == 0x00c00000);
    OA_CHECK(fix.heading_to.z == high);
    const int32_t reach = 0x03200000;
    const int32_t expect_x = static_cast<int32_t>(
        static_cast<uint32_t>(fix.self.pos_x) +
        static_cast<uint32_t>(-oa::base::game_math::sine_scaled(0x1234, reach))
    );
    const int32_t expect_z = static_cast<int32_t>(
        static_cast<uint32_t>(fix.self.pos_z) +
        static_cast<uint32_t>(-oa::base::game_math::cosine_scaled(0x1234, reach))
    );
    OA_CHECK(fix.goal_at.x == expect_x);
    OA_CHECK(fix.goal_at.z == expect_z);
    OA_CHECK(fix.goal_at.y == 9);
    OA_CHECK(fix.radii[0] == 0x80);
    OA_CHECK(fix.order.flags == 0x700);
    OA_CHECK(fix.wait_n == 0);
}

void test_map_edge_stays() {
    Fix fix;
    pull_on(fix);
    constexpr uint32_t div = 0x1c0u;
    constexpr int32_t high = static_cast<int32_t>((div + 0xff40u) << 16);
    fix.game->screen_div_x = static_cast<int32_t>(div);
    fix.game->screen_div_y = static_cast<int32_t>(div);
    fix.self.pos_x = 0x00c00000;
    fix.self.pos_z = high;
    OA_CHECK(fix.follow() == 2);
    OA_CHECK(fix.heading_to.x == 0x00c00000);
    OA_CHECK(fix.heading_to.z == high);
    Fix wrapped;
    pull_on(wrapped);
    wrapped.self.pos_x = 0x00c00000;
    wrapped.self.pos_z = static_cast<int32_t>(0xff400000u);
    OA_CHECK(wrapped.follow() == 2);
    OA_CHECK(wrapped.heading_to.x == static_cast<int32_t>(0xff400000u));
    OA_CHECK(wrapped.heading_to.z == 0x00c00000);
}

void test_step_out() {
    Fix fix;
    fix.order.phase = 1;
    fix.set_stage(fix.self, 5);
    fix.self.footprint_x = 2;
    fix.minstd_set = 1;
    fix.minstd_value[0] = 3;
    OA_CHECK(fix.follow() == 2);
    OA_CHECK(fix.last_name != nullptr && std::strcmp(fix.last_name, "VTOL_StepOut") == 0);
    OA_CHECK(fix.draft.approach == ((3 + 2) << 4));
    OA_CHECK(fix.minstd_bound[0] == 15);
    OA_CHECK(fix.draft.subject == 0);
    OA_CHECK(fix.order.phase == 1);
    OA_CHECK(fix.wait_delay[0] == 1);
    OA_CHECK(fix.spans == 0);
    fix.set_stage(fix.self, 4);
    fix.drafts = 0;
    OA_CHECK(fix.follow() == 1);
    OA_CHECK(fix.drafts == 0);
    fix.set_stage(fix.self, static_cast<int8_t>(0xff));
    fix.order.phase = 1;
    fix.drafts = 0;
    OA_CHECK(fix.follow() == 1);
    OA_CHECK(fix.drafts == 0);
    fix.order.phase = 0;
    fix.set_stage(fix.self, 5);
    fix.drafts = 0;
    OA_CHECK(fix.follow() == 1);
    OA_CHECK(fix.drafts == 0);
}

void test_step_out_rejected() {
    Fix fix;
    fix.order.phase = 1;
    fix.set_stage(fix.self, 5);
    fix.reject = "VTOL_StepOut";
    OA_CHECK(fix.follow() == 8);
    OA_CHECK(fix.live_pieces() == 0);
}

void test_far_slot() {
    Fix fix;
    fix.hooks.within_span = [](int32_t mode, int32_t flag, KingdomsUnit&) {
        active->span_mode[active->spans] = mode;
        active->span_flag[active->spans] = flag;
        ++active->spans;
        return mode == 3 ? 1 : 0;
    };
    fix.order.goal_x = 0;
    fix.slot.x = 0x100000;
    fix.order.script_flags = k_far;
    OA_CHECK(fix.follow() == 2);
    OA_CHECK(fix.releases == 1);
    OA_CHECK(fix.drops == 1);
    OA_CHECK(fix.drop_value == 0);
    OA_CHECK(fix.minstd_bound[0] == 4);
    fix.releases = 0;
    fix.minstd_i = 0;
    fix.minstd_set = 1;
    fix.minstd_value[0] = 1;
    OA_CHECK(fix.follow() == 0);
    OA_CHECK(fix.releases == 0);
    OA_CHECK((fix.order.script_flags & k_far) != 0);
    OA_CHECK(fix.draft.span == -2);
    OA_CHECK(std::strcmp(fix.last_name, "VTOL_Move_Formation") == 0);
}

void test_formation_spans() {
    Fix fix;
    fix.hooks.within_span = [](int32_t mode, int32_t flag, KingdomsUnit&) {
        active->span_mode[active->spans] = mode;
        active->span_flag[active->spans] = flag;
        ++active->spans;
        return mode == 3 ? 1 : 0;
    };
    OA_CHECK(fix.follow() == 0);
    OA_CHECK(fix.span_mode[0] == 3 && fix.span_flag[0] == 1);
    OA_CHECK(fix.spans == 1);
    OA_CHECK(fix.draft.span == -2);
    fix.reject = "VTOL_Move_Formation";
    const int kept = fix.live_pieces();
    OA_CHECK(fix.follow() == 7);
    OA_CHECK(fix.live_pieces() == kept);
    fix.reject = nullptr;
    fix.hooks.within_span = [](int32_t mode, int32_t flag, KingdomsUnit&) {
        active->span_mode[active->spans] = mode;
        active->span_flag[active->spans] = flag;
        ++active->spans;
        return mode == 4 ? 1 : 0;
    };
    fix.spans = 0;
    OA_CHECK(fix.follow() == 0);
    OA_CHECK(fix.span_mode[0] == 3 && fix.span_mode[1] == 4);
    OA_CHECK(fix.span_flag[1] == 0);
    OA_CHECK(fix.draft.span == 4);
}

void test_clear_far_bit() {
    Fix fix;
    fix.order.script_flags = k_far;
    fix.order.phase = 3;
    OA_CHECK(fix.follow() == 7);
    OA_CHECK(fix.minstd_bound[0] == 10);
    OA_CHECK((fix.order.script_flags & k_far) == 0);
    fix.order.script_flags = k_far;
    fix.minstd_i = 0;
    fix.minstd_set = 1;
    fix.minstd_value[0] = 1;
    OA_CHECK(fix.follow() == 7);
    OA_CHECK((fix.order.script_flags & k_far) != 0);
}

void test_takeoff() {
    Fix fix;
    fix.order.phase = 0;
    fix.order.move_state = 0x7ff;
    fix.self.motion = 0;
    OA_CHECK(fix.follow() == 7);
    fix.self.motion = 1;
    fix.self_def.trait_flags = 0;
    OA_CHECK(fix.follow() == 7);
    fix.self_def.trait_flags = k_can_fly;
    OA_CHECK(fix.follow() == 1);
    OA_CHECK(fix.prepares == 1);
    OA_CHECK(fix.flights == 1);
    OA_CHECK(fix.flight_a == 0 && fix.flight_b == 0);
    OA_CHECK(fix.order.move_state == 0x0ff);
    OA_CHECK(fix.weapon_code == 3);
}

void test_orbit() {
    Fix fix;
    fix.order.phase = 1;
    fix.order.goal_x = 10;
    fix.order.goal_y = 4;
    fix.order.goal_z = 7;
    fix.self.pos_x = 10 + (240 << 16);
    fix.self.pos_z = 7;
    fix.heading_value = 0x20;
    fix.minstd_set = 4;
    fix.minstd_value[0] = 1;
    fix.minstd_value[1] = 2;
    fix.minstd_value[2] = 0x100;
    fix.minstd_value[3] = 0;
    OA_CHECK(fix.follow() == 1);
    OA_CHECK(fix.minstd_bound[0] == 5);
    OA_CHECK(fix.minstd_bound[1] == 5);
    OA_CHECK(fix.minstd_bound[2] == 0x10000);
    OA_CHECK(fix.minstd_bound[3] == 10);
    const int32_t lateral = ((1 + 8) << 4) << 16;
    const int32_t radial = (2 << 4) << 16;
    const int32_t x = static_cast<int32_t>(
        static_cast<uint32_t>(10) +
        static_cast<uint32_t>(-oa::base::game_math::sine_scaled(0x20, lateral)) +
        static_cast<uint32_t>(-oa::base::game_math::sine_scaled(0x100, radial))
    );
    OA_CHECK(fix.goal_at.x == x);
    OA_CHECK(fix.goal_at.y == 4);
    OA_CHECK(fix.radii[0] == 80);
    OA_CHECK(fix.wait_delay[0] == 1);
    OA_CHECK(fix.order.ready_at == 1001);
}

void test_orbit_speed() {
    Fix fix;
    fix.order.phase = 1;
    fix.self.pos_x = 720 << 16;
    fix.self_def.max_velocity = 0x30000;
    OA_CHECK(fix.follow() == 1);
    OA_CHECK(fix.radii[0] == (0x0a << 4));
    Fix fast;
    fast.order.phase = 1;
    fast.self.pos_x = 720 << 16;
    fast.self_def.max_velocity = 0x30001;
    OA_CHECK(fast.follow() == 1);
    OA_CHECK(fast.radii[0] == (0x0f << 4));
}

void test_phase_two() {
    Fix fix;
    fix.order.phase = 2;
    OA_CHECK(fix.follow(0x700) == 6);
    OA_CHECK(fix.order.phase == 1);
    fix.order.phase = 2;
    OA_CHECK(fix.follow(0x0ff) != 6);
    fix.order.phase = 2;
    fix.chosen = k_cargo;
    fix.order.flags = 0x11;
    OA_CHECK(fix.follow() == 3);
    OA_CHECK(fix.order.flags == 0);
    OA_CHECK(fix.queue_args[0] == 0 && fix.queue_args[1] == 0);
    OA_CHECK(fix.queue_args[2] == 1 && fix.queue_args[3] == 1);
    OA_CHECK(fix.visits == 0);
    fix.hooks.queue_chosen = [](KingdomsUnit&, uint32_t, int32_t, int32_t, int32_t, int32_t) {
        return 0;
    };
    fix.order.phase = 2;
    OA_CHECK(fix.follow() == 2);
    OA_CHECK(fix.visits == 0);
    OA_CHECK(fix.wait_delay[0] == 5);
    OA_CHECK(fix.flags_at_wait[0] == 0);
    OA_CHECK(fix.order.flags == (0x700 | 1u));
    OA_CHECK(fix.minstd_bound[1] == 10);
}

void test_visit() {
    Fix fix;
    fix.order.phase = 2;
    fix.hooks.queue_chosen = [](KingdomsUnit&, uint32_t, int32_t, int32_t, int32_t, int32_t) {
        return 0;
    };
    fix.self_def.capability_flags = k_builder_cap;
    fix.self_def.sight_distance = 3;
    fix.visit_push = 1;
    fix.visit_refs[0] = k_cargo;
    fix.cargo.flags = k_alive | k_structure;
    fix.cargo.seat = k_other_seat;
    fix.seat.occupied = 1;
    fix.seat.status = 2;
    fix.cargo.build_remaining = std::numeric_limits<float>::quiet_NaN();
    fix.seat.allied[1] = 1;
    fix.self.pos_x = 0x12340000;
    fix.self.pos_z = static_cast<int32_t>(0xffff0000u);
    fix.script_text = "A";
    OA_CHECK(fix.follow() == 3);
    OA_CHECK(fix.visit_sight == (3 << 16));
    const auto mark = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(&fix.order) >> 24);
    OA_CHECK(fix.visit_mark == mark);
    OA_CHECK(fix.script_command == 8);
    OA_CHECK(fix.script_picked == &fix.cargo);
    OA_CHECK(fix.draft.script_id == static_cast<uint8_t>('A'));
    OA_CHECK(fix.draft.subject == k_cargo);
    OA_CHECK(fix.draft.span == 3);
    OA_CHECK(fix.order.phase == 1);
    OA_CHECK(fix.order.flags == 0);
    orders::LandingOrder& piece = fix.stores.pieces[0];
    OA_CHECK(piece.mark_x == 0x1234);
    OA_CHECK(piece.mark_z == static_cast<int16_t>(0xffff));
    fix.script_text = "";
    fix.order.phase = 2;
    OA_CHECK(fix.follow() == 2);
    fix.script_text = "B";
    fix.cargo.build_remaining = -1.f;
    fix.order.phase = 2;
    OA_CHECK(fix.follow() == 3);
    OA_CHECK(fix.script_picked == &fix.self);
    fix.cargo.build_remaining = 0.f;
    fix.seat.allied[1] = 0;
    fix.order.phase = 2;
    fix.chats = 0;
    const int before = fix.drafts;
    OA_CHECK(fix.follow() == 2);
    OA_CHECK(fix.drafts == before);
    fix.seat.occupied = 0;
    fix.cargo.flags = k_alive;
    fix.seat.allied[0] = 1;
    fix.cargo.seat = k_seat;
    fix.order.phase = 2;
    OA_CHECK(fix.follow() == 3);
    OA_CHECK(fix.script_picked == &fix.cargo);
}

void test_landing_refuse() {
    Fix fix;
    OA_CHECK(fix.landing() == 8);
    OA_CHECK(std::strcmp(fix.chat, "UNITCHATTER_TRANSPORTFAILED") == 0);
    fix.arm_landing();
    fix.cargo.flags = 0;
    OA_CHECK(fix.landing() == 8);
    fix.cargo.flags = k_alive | k_withheld;
    OA_CHECK(fix.landing() == 8);
    fix.cargo.flags = k_alive;
    OA_CHECK(fix.landing(8) == 8);
    OA_CHECK(fix.landing(4) != 8 || fix.cargo.carrier == k_self);
    fix.game->sea_level = 2;
    fix.cargo_def.extent_or_model = 0;
    fix.cargo.pos_y = 2 << 16;
    fix.cargo.carrier = k_self;
    OA_CHECK(fix.landing() == 8);
    fix.cargo.pos_y = (2 << 16) + 1;
    OA_CHECK(fix.landing() == 5);
    OA_CHECK(fix.chats >= 1);
}

void test_landing_carriers() {
    Fix fix;
    fix.arm_landing();
    fix.cargo.carrier = k_self;
    const int chats = fix.chats;
    OA_CHECK(fix.landing() == 5);
    OA_CHECK(fix.chats == chats);
    fix.cargo.carrier = 0x999;
    OA_CHECK(fix.landing() == 8);
    OA_CHECK(fix.chats == chats);
    fix.cargo.carrier = 0;
    fix.cargo.node_list = 0;
    OA_CHECK(fix.landing() == 8);
    fix.cargo.node_list = k_node;
    fix.node.script_id = 2;
    OA_CHECK(fix.landing() == 8);
    fix.node.script_id = 1;
    fix.node.owner_ref = 0;
    OA_CHECK(fix.landing() == 8);
    fix.node.owner_ref = k_self;
    fix.carry_answer = 0;
    OA_CHECK(fix.landing() == 8);
    OA_CHECK(std::strcmp(fix.chat, "UNITCHATTER_CANNOTTRANSPORTTARGET") == 0);
}

void test_landing_phases() {
    Fix fix;
    fix.arm_landing();
    fix.order.phase = 4;
    OA_CHECK(fix.landing() == 7);
    fix.order.phase = 0;
    fix.self.motion = 0;
    OA_CHECK(fix.landing() == 7);
    fix.self.motion = 1;
    fix.self_def.trait_flags = 0;
    OA_CHECK(fix.landing() == 7);
    fix.self_def.trait_flags = k_can_fly;
    fix.self_def.transport_distance = 0x0f;
    OA_CHECK(fix.landing() == 8);
    OA_CHECK(fix.flights == 0);
    fix.self_def.transport_distance = 0x10;
    OA_CHECK(fix.landing() == 1);
    OA_CHECK(fix.flight_a == 0 && fix.flight_b == 0);
    OA_CHECK(fix.wait_delay[0] == 1);
    fix.order.phase = 2;
    fix.order.approach = 4;
    OA_CHECK(fix.landing() == 8);
    fix.order.approach = 3;
    fix.motion_value = 1;
    OA_CHECK(fix.landing() == 2);
    OA_CHECK(fix.order.approach == 4);
    OA_CHECK(fix.order.hover == 0);
    OA_CHECK(fix.wait_delay[1] == 6);
    fix.order.approach = 0;
    fix.order.hover = 0x0f;
    fix.motion_value = 0;
    OA_CHECK(fix.landing() == 1);
    OA_CHECK(fix.order.hover == 0x0f);
    fix.order.hover = 0;
    fix.cargo.pos_x = 3;
    OA_CHECK(fix.landing() == 2);
    OA_CHECK(std::strcmp(fix.cob_name, "load") == 0);
    OA_CHECK(fix.cob_code == 4);
    OA_CHECK(fix.cob_at.x == 3);
    OA_CHECK(fix.effect_ref[0] == 0x31);
    OA_CHECK(fix.effect_ref[1] == 0x32);
    OA_CHECK(fix.order.hover == 1);
    OA_CHECK(fix.wait_delay[2] == 1);
    fix.order.phase = 3;
    fix.cargo.carrier = 0;
    OA_CHECK(fix.landing() == 5);
    OA_CHECK(fix.carry_cargo == k_cargo);
    OA_CHECK(fix.carry_transport == k_self);
    OA_CHECK(fix.carry_args[0] == -1 && fix.carry_args[1] == 0 && fix.carry_args[2] == 1);
    fix.order.phase = 3;
    fix.cargo.carrier = 1;
    OA_CHECK(fix.landing() == 8);
}

void test_landing_close_and_far() {
    Fix fix;
    fix.arm_landing();
    fix.order.phase = 1;
    fix.self_def.transport_distance = 0x10;
    fix.self.pos_x = 0x100000;
    fix.cargo.pos_x = 0;
    fix.self.heading = 0x33;
    OA_CHECK(fix.landing() == 1);
    OA_CHECK((fix.cargo.dirty_bits & k_load) != 0);
    OA_CHECK(fix.radii[0] == 0x10);
    const int32_t magnitude = (0x10 + 0x190) << 17;
    const int32_t x = static_cast<int32_t>(
        static_cast<uint32_t>(fix.self.pos_x) +
        static_cast<uint32_t>(-oa::base::game_math::sine_scaled(0x33, magnitude))
    );
    const int32_t z = static_cast<int32_t>(
        static_cast<uint32_t>(fix.self.pos_z) +
        static_cast<uint32_t>(-oa::base::game_math::cosine_scaled(0x33, magnitude))
    );
    OA_CHECK(fix.goal_at.x == x);
    OA_CHECK(fix.goal_at.z == z);
    OA_CHECK(fix.order.approach == 0);
    OA_CHECK(fix.order.hover == 0);
    OA_CHECK(fix.wait_delay[0] == 1);
    fix.self.pos_x = 0x110000;
    fix.cargo.dirty_bits = 0;
    fix.window_n = 1;
    fix.window[0].flags = k_alive;
    fix.window[0].node_list = k_node;
    fix.window[0].pos_x = fix.self.pos_x;
    fix.seat.units_begin = k_window;
    fix.seat.units_end = k_window;
    OA_CHECK(fix.landing() == 0);
    OA_CHECK(std::strcmp(fix.last_name, "VTOL_PICKUP") == 0);
    OA_CHECK(fix.draft.subject == k_window);
    fix.reject = "VTOL_PICKUP";
    fix.self.pos_x = 49 << 16;
    fix.self_def.transport_distance = 0x30;
    fix.minstd_i = 0;
    fix.minstd_set = 2;
    fix.minstd_value[0] = 0;
    fix.minstd_value[1] = 2;
    OA_CHECK(fix.landing() == 2);
    OA_CHECK(fix.live_pieces() == 2);
    OA_CHECK(fix.seek_target == k_cargo);
    OA_CHECK(fix.radii[fix.radius_n - 1] == 0x30 - 1);
    OA_CHECK(fix.flags_at_wait[fix.wait_n - 1] == (8u | 0x728u));
    OA_CHECK(fix.wait_delay[fix.wait_n - 1] == 2 + 6);
}

void test_landing_stride() {
    Fix fix;
    fix.arm_landing();
    fix.order.phase = 1;
    fix.self.pos_x = 0x110000;
    fix.window_n = 2;
    fix.window[0].flags = k_alive;
    fix.window[0].node_list = k_node;
    fix.window[0].pos_x = fix.self.pos_x;
    fix.window[1].flags = k_alive;
    fix.window[1].node_list = k_node;
    fix.window[1].pos_x = fix.self.pos_x;
    fix.seat.units_begin = k_window;
    fix.seat.units_end = k_window + k_stride;
    fix.minstd_last = true;
    OA_CHECK(fix.landing() == 0);
    OA_CHECK(fix.draft.subject == k_window + k_stride);
}

void test_pickup_gates() {
    Fix fix;
    fix.self_def.capability_flags = 0;
    OA_CHECK(fix.pickup() == 7);
    fix.self_def.capability_flags = k_can_transport;
    fix.self.chain = 0;
    OA_CHECK(fix.pickup() == 5);
    fix.arm_pickup();
    fix.order.phase = 5;
    OA_CHECK(fix.pickup() == 7);
    fix.order.phase = 0;
    fix.order.approach = 9;
    fix.self.motion = 0;
    OA_CHECK(fix.pickup() == 7);
    OA_CHECK(fix.order.approach == 9);
    fix.self.motion = 1;
    fix.self_def.trait_flags = 0;
    OA_CHECK(fix.pickup() == 7);
    fix.self_def.trait_flags = k_can_fly;
    OA_CHECK(fix.pickup(0x700) == 1);
    OA_CHECK(fix.order.approach == 0);
    OA_CHECK(fix.order.hover == 0);
    OA_CHECK(fix.flights == 1);
    OA_CHECK(fix.wait_delay[0] == 1);
}

void test_pickup_phase_one() {
    Fix fix;
    fix.arm_pickup();
    fix.order.phase = 1;
    fix.set_stage(fix.self, 5);
    OA_CHECK(fix.pickup() == 2);
    OA_CHECK(fix.order.phase == 1);
    OA_CHECK(fix.wait_delay[0] == 1);
    fix.set_stage(fix.self, 0);
    fix.cargo.flags = 0;
    OA_CHECK(fix.pickup() == 5);
    OA_CHECK(fix.rebind_chain == k_cargo);
    fix.cargo.flags = k_alive | k_withheld;
    OA_CHECK(fix.pickup() == 5);
    fix.cargo.flags = k_alive;
    fix.rebind_contract = false;
    fix.order.carried_ref = k_cargo;
    fix.cargo.flags = 0;
    OA_CHECK(fix.pickup() == 0);
    OA_CHECK(fix.wait_delay[fix.wait_n - 1] == 1);
    fix.cargo.flags = k_alive;
    fix.self_def.transport_distance = 0x30;
    fix.self.pos_x = 49 << 16;
    fix.order.goal_x = 0;
    fix.minstd_i = 0;
    fix.minstd_set = 1;
    fix.minstd_value[0] = 1;
    OA_CHECK(fix.pickup() == 2);
    OA_CHECK(fix.radii[0] == 0x30 - 0x22);
    OA_CHECK(fix.flags_at_wait[fix.wait_n - 1] == 0x700);
    OA_CHECK(fix.wait_delay[fix.wait_n - 1] == 7);
    OA_CHECK(fix.goal_at.x == 0);
    fix.self.pos_x = 0;
    fix.order.approach = 4;
    fix.self.heading = 0x44;
    OA_CHECK(fix.pickup() == 1);
    OA_CHECK(fix.radii[fix.radius_n - 1] == 0x10);
    OA_CHECK(fix.order.approach == 5);
    const int32_t magnitude = (0x30 + 0x190) << 17;
    const int32_t x = static_cast<int32_t>(
        static_cast<uint32_t>(-oa::base::game_math::sine_scaled(0x44, magnitude))
    );
    OA_CHECK(fix.goal_at.x == x);
}

void test_pickup_cells() {
    Fix fix;
    fix.arm_pickup();
    fix.order.phase = 2;
    fix.order.carried_ref = 0;
    OA_CHECK(fix.pickup() == 0);
    fix.order.carried_ref = k_cargo;
    fix.cargo.carrier = 0;
    OA_CHECK(fix.pickup() == 0);
    fix.cargo.carrier = k_self;
    fix.order.goal_x = 1 << 20;
    fix.order.goal_z = 2 << 20;
    fix.order.hover = 0x0f;
    fix.cell_answer[0] = 1;
    OA_CHECK(fix.pickup() == 4);
    OA_CHECK(fix.order.phase == 4);
    OA_CHECK(fix.cell_packed == (1u | (2u << 16)));
    OA_CHECK(fix.cell_slot == 4);
    OA_CHECK(fix.cell_def == 0x90);
    OA_CHECK(fix.cell_flag[0] == 1 && fix.cell_flag[1] == 0);
    fix.order.phase = 2;
    fix.order.hover = 0;
    fix.order.goal_y = 6;
    fix.cells = 0;
    OA_CHECK(fix.pickup() == 2);
    OA_CHECK(std::strcmp(fix.cob_name, "unload") == 0);
    OA_CHECK(fix.cob_code == 4);
    OA_CHECK(fix.cob_at.y == 6);
    OA_CHECK(fix.order.hover == 1);
    fix.order.phase = 2;
    fix.cell_answer[0] = 0;
    fix.cell_answer[1] = 1;
    fix.cells = 0;
    OA_CHECK(fix.pickup() == 1);
    OA_CHECK(fix.cell_flag[2] == 1 && fix.cell_flag[3] == 1);
    OA_CHECK(fix.flights == 0);
    OA_CHECK(fix.wait_delay[fix.wait_n - 1] == 1);
    fix.cell_answer[1] = 0;
    OA_CHECK(fix.pickup() == 8);
    OA_CHECK(std::strcmp(fix.chat, "UNITCHATTER_TARGETBLOCKED") == 0);
}

void test_pickup_phase_three() {
    Fix fix;
    fix.arm_pickup();
    fix.order.phase = 3;
    fix.order.approach = 6;
    OA_CHECK(fix.pickup() == 9);
    fix.order.approach = 5;
    fix.order.hover = 3;
    OA_CHECK(fix.pickup() == 4);
    OA_CHECK(fix.wait_delay[0] == 10);
    OA_CHECK(fix.order.phase == 1);
    OA_CHECK(fix.order.hover == 0);
}

void test_pickup_park() {
    Fix fix;
    fix.arm_pickup();
    fix.order.phase = 4;
    fix.order.carried_ref = k_cargo;
    fix.order.goal_x = 5;
    fix.order.goal_y = 6;
    fix.order.goal_z = 7;
    fix.cargo.carrier = k_self;
    fix.hooks.send_carry_link =
        [](uint32_t cargo_ref, uint32_t transport, int32_t third, int32_t fourth, int32_t fifth) {
            ++active->carries;
            active->carry_cargo = cargo_ref;
            active->carry_transport = transport;
            active->carry_args[0] = third;
            active->carry_args[1] = fourth;
            active->carry_args[2] = fifth;
        };
    OA_CHECK(fix.pickup() == 7);
    OA_CHECK(fix.parks == 0);
    OA_CHECK(fix.position_unit == k_cargo);
    OA_CHECK(fix.position.x == 5 && fix.position.y == 6 && fix.position.z == 7);
    OA_CHECK(fix.carry_transport == 0);
    OA_CHECK(fix.carry_args[0] == -1 && fix.carry_args[1] == 1 && fix.carry_args[2] == 1);
    fix.hooks.send_carry_link = [](uint32_t, uint32_t, int32_t, int32_t, int32_t) {
        active->cargo.carrier = 0;
    };
    fix.self.flags = k_alive | k_ready;
    fix.self.build_remaining = std::numeric_limits<float>::quiet_NaN();
    fix.set_occupy(fix.self, 0);
    fix.self.carrier = 0;
    fix.self.chain = k_child;
    fix.child.flags = 0;
    OA_CHECK(fix.pickup() == 0);
    OA_CHECK(fix.park.ready_mark == 0);
    OA_CHECK(fix.park.marker == 1);
    OA_CHECK(fix.park.script_id == 1);
    OA_CHECK(fix.park.delay == (1 << 4));
    OA_CHECK(fix.park.approach == 0 && fix.park.hover == 0 && fix.park.span == 0);
    OA_CHECK(fix.park.area_flag == 0);
    OA_CHECK(fix.wait_delay[fix.wait_n - 1] == 1);
    fix.self.flags = k_alive;
    OA_CHECK(fix.pickup() == 0);
    OA_CHECK(fix.park.ready_mark == 1);
    fix.self.flags = k_alive | k_ready;
    fix.self.build_remaining = 1.f;
    OA_CHECK(fix.pickup() == 0);
    OA_CHECK(fix.park.ready_mark == 1);
    fix.self.build_remaining = 0.f;
    fix.set_occupy(fix.self, 1);
    OA_CHECK(fix.pickup() == 0);
    OA_CHECK(fix.park.ready_mark == 1);
    fix.set_occupy(fix.self, 0);
    fix.self.carrier = k_child;
    fix.child.flags = 0;
    OA_CHECK(fix.pickup() == 0);
    OA_CHECK(fix.park.ready_mark == 1);
    fix.child.flags = k_airbase;
    OA_CHECK(fix.pickup() == 0);
    OA_CHECK(fix.park.ready_mark == 0);
    fix.self.carrier = 0;
    fix.self.chain = k_child;
    fix.child.flags = k_alive;
    fix.child_def.footprint_z = 3;
    fix.child_def.footprint_x = 4;
    fix.child_counts[0] = 2;
    fix.child_counts[1] = 5;
    fix.children_n = 0;
    OA_CHECK(fix.pickup() == 0);
    OA_CHECK(fix.children_n == 2);
    OA_CHECK(fix.park.delay == 16 + 5 * 40);
    fix.child_counts[0] = 7;
    fix.children_n = 0;
    OA_CHECK(fix.pickup() == 0);
    OA_CHECK(fix.children_n == 1);
    OA_CHECK(fix.park.delay == 16 + 6 * 40);
    fix.reject = "PARK";
    fix.children_n = 0;
    fix.child.flags = 0;
    OA_CHECK(fix.pickup() == 0);
    OA_CHECK(fix.parks >= 1);
    OA_CHECK(fix.park.script_id == 0);
}

void test_query() {
    Fix fix;
    fix.miss_answer = 1;
    OA_CHECK(fix.query(7) == 7);
    OA_CHECK(fix.queries == 0);
    OA_CHECK(fix.miss_piece == 7);
    fix.misses = 0;
    OA_CHECK(fix.query(-1) == -1);
    OA_CHECK(fix.misses == 0);
    OA_CHECK(fix.queries == 1);
    OA_CHECK(fix.query_count == 4);
    OA_CHECK(std::strcmp(fix.query_name, "QueryLandingPad") == 0);
    OA_CHECK(fix.query_script == 0x77);
    fix.query_pads[0] = -1;
    fix.query_pads[1] = -1;
    fix.query_pads[2] = -1;
    fix.query_pads[3] = 9;
    OA_CHECK(fix.query(-1) == 9);
    fix.miss_answer = 0;
    OA_CHECK(fix.query(3) == -1);
}

#ifndef _WIN32
void miss_heading(Fix& f) {
    pull_on(f);
    f.hooks.heading_between = nullptr;
    f.follow();
}

void miss_script(Fix& f) {
    f.order.phase = 1;
    f.set_stage(f.self, 5);
    f.hooks.script_id_of = nullptr;
    f.follow();
}

void miss_build(Fix& f) {
    f.order.phase = 1;
    f.set_stage(f.self, 5);
    f.hooks.build_order = nullptr;
    f.follow();
}

void miss_queue(Fix& f) {
    f.order.phase = 1;
    f.set_stage(f.self, 5);
    f.hooks.queue_order = nullptr;
    f.follow();
}

void miss_drop(Fix& f) {
    f.order.phase = 1;
    f.set_stage(f.self, 5);
    f.reject = "VTOL_StepOut";
    f.hooks.drop_piece = nullptr;
    f.follow();
}

void miss_wait(Fix& f) {
    f.order.phase = 1;
    f.set_stage(f.self, 5);
    f.hooks.wait_order = nullptr;
    f.follow();
}

void miss_goal(Fix& f) {
    pull_on(f);
    f.hooks.init_goal_at_point = nullptr;
    f.follow();
}

void miss_seek(Fix& f) {
    f.arm_landing();
    f.order.phase = 1;
    f.self.pos_x = 0x110000;
    f.seat.units_begin = 1;
    f.seat.units_end = 0;
    f.hooks.init_goal_seek = nullptr;
    f.landing();
}

void miss_arrival(Fix& f) {
    pull_on(f);
    f.hooks.set_arrival = nullptr;
    f.follow();
}

void miss_replace(Fix& f) {
    pull_on(f);
    f.hooks.replace_goal = nullptr;
    f.follow();
}

void miss_within(Fix& f) {
    f.hooks.within_span = nullptr;
    f.follow();
}

void miss_span(Fix& f) {
    f.hooks.within_span = [](int32_t, int32_t, KingdomsUnit&) { return 1; };
    f.hooks.span_point = nullptr;
    f.follow();
}

void miss_span_null(Fix& f) {
    f.hooks.within_span = [](int32_t, int32_t, KingdomsUnit&) { return 1; };
    f.span_missing = true;
    f.follow();
}

void miss_minstd(Fix& f) {
    f.order.phase = 1;
    f.set_stage(f.self, 5);
    f.hooks.minstd = nullptr;
    f.follow();
}

void miss_release(Fix& f) {
    f.hooks.within_span = [](int32_t, int32_t, KingdomsUnit&) { return 1; };
    f.slot.x = 0x100000;
    f.order.script_flags = k_far;
    f.hooks.release_formation = nullptr;
    f.follow();
}

void miss_drop_orders(Fix& f) {
    f.hooks.within_span = [](int32_t, int32_t, KingdomsUnit&) { return 1; };
    f.slot.x = 0x100000;
    f.order.script_flags = k_far;
    f.hooks.drop_order_pieces = nullptr;
    f.follow();
}

void miss_prepare(Fix& f) {
    f.hooks.prepare_piece = nullptr;
    f.follow();
}

void miss_flight(Fix& f) {
    f.hooks.begin_flight = nullptr;
    f.follow();
}

void miss_weapons(Fix& f) {
    f.hooks.signal_weapons = nullptr;
    f.follow();
}

void miss_chosen(Fix& f) {
    f.order.phase = 2;
    f.hooks.chosen_subject = nullptr;
    f.follow();
}

void miss_queue_chosen(Fix& f) {
    f.order.phase = 2;
    f.chosen = k_cargo;
    f.hooks.queue_chosen = nullptr;
    f.follow();
}

void miss_visit(Fix& f) {
    f.order.phase = 2;
    f.hooks.queue_chosen = [](KingdomsUnit&, uint32_t, int32_t, int32_t, int32_t, int32_t) {
        return 0;
    };
    f.self_def.capability_flags = k_builder_cap;
    f.hooks.visit_area = nullptr;
    f.follow();
}

void miss_choose(Fix& f) {
    f.order.phase = 2;
    f.hooks.queue_chosen = [](KingdomsUnit&, uint32_t, int32_t, int32_t, int32_t, int32_t) {
        return 0;
    };
    f.self_def.trait_flags |= k_builder_trait;
    f.visit_push = 1;
    f.visit_refs[0] = k_self;
    f.hooks.choose_script = nullptr;
    f.follow();
}

void miss_choose_null(Fix& f) {
    f.order.phase = 2;
    f.hooks.queue_chosen = [](KingdomsUnit&, uint32_t, int32_t, int32_t, int32_t, int32_t) {
        return 0;
    };
    f.self_def.trait_flags |= k_builder_trait;
    f.visit_push = 1;
    f.visit_refs[0] = k_self;
    f.script_null = true;
    f.follow();
}

void miss_unit(Fix& f) {
    f.arm_landing();
    f.hooks.unit_at = nullptr;
    f.landing();
}

void miss_unit_null(Fix& f) {
    f.arm_landing();
    f.order.carried_ref = 0x999;
    f.landing();
}

void miss_definition(Fix& f) {
    f.hooks.definition_of = nullptr;
    f.follow();
}

void miss_definition_null(Fix& f) {
    f.hooks.definition_of = [](const KingdomsUnit&) {
        return static_cast<const KingdomsUnitDef*>(nullptr);
    };
    f.follow();
}

void miss_seat(Fix& f) {
    f.arm_landing();
    f.order.phase = 1;
    f.self.pos_x = 0x110000;
    f.hooks.player_at = nullptr;
    f.landing();
}

void miss_seat_null(Fix& f) {
    f.arm_landing();
    f.order.phase = 1;
    f.self.pos_x = 0x110000;
    f.self.seat = 0x99;
    f.landing();
}

void miss_node(Fix& f) {
    f.arm_landing();
    f.hooks.node_at = nullptr;
    f.landing();
}

void miss_ref(Fix& f) {
    f.arm_landing();
    f.hooks.ref_of = nullptr;
    f.landing();
}

void miss_motion(Fix& f) {
    f.arm_landing();
    f.order.phase = 2;
    f.hooks.motion_word = nullptr;
    f.landing();
}

void miss_carry(Fix& f) {
    f.arm_landing();
    f.hooks.can_carry = nullptr;
    f.landing();
}

void miss_chat(Fix& f) {
    f.hooks.send_chat = nullptr;
    f.landing();
}

void miss_rebind(Fix& f) {
    f.arm_pickup();
    f.order.phase = 1;
    f.hooks.rebind_subject = nullptr;
    f.pickup();
}

void miss_cells(Fix& f) {
    f.arm_pickup();
    f.order.phase = 2;
    f.cargo.carrier = k_self;
    f.hooks.test_cells = nullptr;
    f.pickup();
}

void miss_cob(Fix& f) {
    f.arm_landing();
    f.order.phase = 2;
    f.hooks.signal_cob = nullptr;
    f.landing();
}

void miss_effect(Fix& f) {
    f.arm_landing();
    f.order.phase = 2;
    f.hooks.spawn_effect = nullptr;
    f.landing();
}

void miss_position(Fix& f) {
    f.arm_pickup();
    f.order.phase = 4;
    f.hooks.send_position = nullptr;
    f.pickup();
}

void miss_link(Fix& f) {
    f.arm_landing();
    f.order.phase = 3;
    f.hooks.send_carry_link = nullptr;
    f.landing();
}

void miss_children(Fix& f) {
    f.arm_pickup();
    f.order.phase = 4;
    f.self.chain = k_child;
    f.hooks.count_children = nullptr;
    f.pickup();
}

void miss_park(Fix& f) {
    f.arm_pickup();
    f.order.phase = 4;
    f.self.chain = k_child;
    f.child.flags = 0;
    f.hooks.build_park = nullptr;
    f.pickup();
}

void miss_chain(Fix& f) {
    f.hooks.chain_misses_mark = nullptr;
    f.query(1);
}

void miss_pads(Fix& f) {
    f.hooks.query_pads = nullptr;
    f.query(-1);
}

void miss_pieces(Fix& f) {
    f.order.phase = 1;
    f.set_stage(f.self, 5);
    for (int i = 0; i < 8; ++i)
        f.follow();
    f.follow();
}

void miss_goals(Fix& f) {
    pull_on(f);
    for (int i = 0; i < 8; ++i)
        f.follow();
    f.follow();
}

void miss_visits(Fix& f) {
    f.order.phase = 2;
    f.hooks.queue_chosen = [](KingdomsUnit&, uint32_t, int32_t, int32_t, int32_t, int32_t) {
        return 0;
    };
    f.self_def.capability_flags = k_builder_cap;
    f.visit_push = 65;
    f.hooks.visit_area = [](KingdomsUnit&,
                            KingdomsPlayer&,
                            const orders::LandingPos&,
                            int32_t,
                            uint8_t,
                            void (*sink)(void*, uint32_t),
                            void* context) {
        for (int i = 0; i < 65; ++i)
            sink(context, k_self);
    };
    f.follow();
}

void miss_candidates(Fix& f) {
    f.arm_landing();
    f.order.phase = 1;
    f.self.pos_x = 0x110000;
    f.window_n = 65;
    for (int i = 0; i < 65; ++i) {
        f.window[i].flags = k_alive;
        f.window[i].node_list = k_node;
        f.window[i].pos_x = f.self.pos_x;
    }
    f.seat.units_begin = k_window;
    f.seat.units_end = k_window + 64u * k_stride;
    f.landing();
}

void miss_foreign(Fix& f) {
    f.order.phase = 1;
    f.set_stage(f.self, 5);
    f.hooks.build_order = [](orders::LandingOrder&, const orders::LandingDraft&) {
        return static_cast<orders::LandingOrder*>(nullptr);
    };
    f.follow();
}
#endif

} // namespace

int main() {
    test_map_clamp();
    test_map_edge_stays();
    test_step_out();
    test_step_out_rejected();
    test_far_slot();
    test_formation_spans();
    test_clear_far_bit();
    test_takeoff();
    test_orbit();
    test_orbit_speed();
    test_phase_two();
    test_visit();
    test_landing_refuse();
    test_landing_carriers();
    test_landing_phases();
    test_landing_close_and_far();
    test_landing_stride();
    test_pickup_gates();
    test_pickup_phase_one();
    test_pickup_cells();
    test_pickup_phase_three();
    test_pickup_park();
    test_query();
#ifndef _WIN32
    Fix fix;
    expect_abort(fix, "heading_between", miss_heading);
    expect_abort(fix, "script_id_of", miss_script);
    expect_abort(fix, "build_order", miss_build);
    expect_abort(fix, "queue_order", miss_queue);
    expect_abort(fix, "drop_piece", miss_drop);
    expect_abort(fix, "wait_order", miss_wait);
    expect_abort(fix, "init_goal_at_point", miss_goal);
    expect_abort(fix, "init_goal_seek", miss_seek);
    expect_abort(fix, "set_arrival", miss_arrival);
    expect_abort(fix, "replace_goal", miss_replace);
    expect_abort(fix, "within_span", miss_within);
    expect_abort(fix, "span_point", miss_span);
    expect_abort(fix, "span point", miss_span_null);
    expect_abort(fix, "minstd", miss_minstd);
    expect_abort(fix, "release_formation", miss_release);
    expect_abort(fix, "drop_order_pieces", miss_drop_orders);
    expect_abort(fix, "prepare_piece", miss_prepare);
    expect_abort(fix, "begin_flight", miss_flight);
    expect_abort(fix, "signal_weapons", miss_weapons);
    expect_abort(fix, "chosen_subject", miss_chosen);
    expect_abort(fix, "queue_chosen", miss_queue_chosen);
    expect_abort(fix, "visit_area", miss_visit);
    expect_abort(fix, "choose_script", miss_choose);
    expect_abort(fix, "choose script", miss_choose_null);
    expect_abort(fix, "unit_at", miss_unit);
    expect_abort(fix, "unit", miss_unit_null);
    expect_abort(fix, "definition_of", miss_definition);
    expect_abort(fix, "unit definition", miss_definition_null);
    expect_abort(fix, "player_at", miss_seat);
    expect_abort(fix, "seat", miss_seat_null);
    expect_abort(fix, "node_at", miss_node);
    expect_abort(fix, "ref_of", miss_ref);
    expect_abort(fix, "motion_word", miss_motion);
    expect_abort(fix, "can_carry", miss_carry);
    expect_abort(fix, "send_chat", miss_chat);
    expect_abort(fix, "rebind_subject", miss_rebind);
    expect_abort(fix, "test_cells", miss_cells);
    expect_abort(fix, "signal_cob", miss_cob);
    expect_abort(fix, "spawn_effect", miss_effect);
    expect_abort(fix, "send_position", miss_position);
    expect_abort(fix, "send_carry_link", miss_link);
    expect_abort(fix, "count_children", miss_children);
    expect_abort(fix, "build_park", miss_park);
    expect_abort(fix, "chain_misses_mark", miss_chain);
    expect_abort(fix, "query_pads", miss_pads);
    expect_abort(fix, "list full: order pieces", miss_pieces);
    expect_abort(fix, "list full: air goals", miss_goals);
    expect_abort(fix, "list full: visited units", miss_visits);
    expect_abort(fix, "list full: landing candidates", miss_candidates);
    expect_abort(fix, "order piece", miss_foreign);
#endif
    return oa::test::check_exit_status();
}
