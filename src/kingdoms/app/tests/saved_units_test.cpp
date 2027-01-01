// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit lookup and restoration from a bank with live order storage.
#include "saved_units.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <memory>

namespace {
using namespace oa::kingdoms;
namespace sb = oa::data::save_bank;
namespace orders = sim::orders;
using oa::base::bytes::store_le16;
using oa::base::bytes::store_le32;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/app/tests/cases/saved_units_test.txt"};

enum SimEvalUnitExprBuffer : int8_t { sim_eval_unit_expr_game, sim_eval_unit_expr_units, sim_eval_unit_expr_bank, sim_eval_unit_expr_orders };

struct SimEvalUnitExprCase {
    const char* name{};
    uint16_t slot{};
    oa::test::Ref account{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t units_flags{};
    uint16_t units_number{};
    uint32_t units_squad{};
    uint32_t units_linked_flags{};
    oa::test::Ref units_ordinary{};
    oa::test::Ref units_secondary{};
    oa::test::Ref units_credit{};
    uint8_t orders_kind0{};
    uint32_t orders_flags0{};
    uint8_t orders_kind1{};
    uint32_t orders_flags1{};
    uint8_t orders_kind2{};
    uint32_t orders_flags2{};
    uint8_t orders_kind3{};
    uint32_t orders_flags3{};
    oa::test::Ref orders_next0{};
    oa::test::Ref orders_next1{};
    oa::test::Ref orders_next2{};
    oa::test::Ref orders_next3{};
    oa::test::Ref world{};
    oa::test::Ref result{};
    /// Index into sim_eval_unit_expr_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sim_eval_unit_expr_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SimEvalUnitExprCalled : uint8_t { sim_eval_unit_expr_calls_count, sim_eval_unit_expr_calls_open, sim_eval_unit_expr_calls_seek, sim_eval_unit_expr_calls_read, sim_eval_unit_expr_calls_definition, sim_eval_unit_expr_calls_create, sim_eval_unit_expr_calls_acc, sim_eval_unit_expr_calls_motion, sim_eval_unit_expr_calls_assign, sim_eval_unit_expr_calls_watched, sim_eval_unit_expr_calls_squad, sim_eval_unit_expr_calls_format, sim_eval_unit_expr_calls_script_blob, sim_eval_unit_expr_calls_script, sim_eval_unit_expr_calls_refresh, sim_eval_unit_expr_calls_attach, sim_eval_unit_expr_calls_allocate, sim_eval_unit_expr_calls_read_order, sim_eval_unit_expr_calls_destroy, sim_eval_unit_expr_calls_release, sim_eval_unit_expr_calls_activate };
using SimEvalUnitExprCall = oa::test::Call<SimEvalUnitExprCalled, 10>;

inline const auto& sim_eval_unit_expr_cases = reference_file.cases<SimEvalUnitExprCase, 25>("sim_eval_unit_expr");
inline const auto& sim_eval_unit_expr_changes = reference_file.changes<1636>("sim_eval_unit_expr");
inline const auto& sim_eval_unit_expr_calls = reference_file.calls<SimEvalUnitExprCalled, 10, 352>("sim_eval_unit_expr");


// The numbered blob common to the placement cases, with each case's
// differing inputs and recorded links expressed as one-based store slots.
constexpr uint8_t unit_data[] = {
    69, 77, 69, 78, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 17, 0, 0, 0, 34,
    0, 0, 0, 51, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
    10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25,
    26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41,
    42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57,
    58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 0, 0, 0,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    32, 33, 34, 35, 36, 37, 38, 0, 40, 41, 42, 43, 44, 45, 46, 47,
    48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63,
    64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79,
    80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95,
    96, 97, 98, 0, 0, 0, 0, 0, 0, 0, 0,
};

struct UnitCase {
    uint32_t orders{}, motion{};
    uint16_t carrier{}, credit{};
    int8_t piece{}, tracks{};
    uint32_t flags{}, extra{}, initial_flags{};
    uint32_t ordinary{}, secondary{}, credited{}, next[4]{};
};

constexpr UnitCase records[] = {
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {0, 0, 0, 0, 1, 0, 0, 0, 16777216, 0, 0, 0, {0, 0, 0, 0}},
    {0, 1, 0, 0, 1, 7, 268435455, 511, 16777219, 0, 0, 0, {0, 0, 0, 0}},
    {0, 0, 0, 0, 1, 8, 1431655765, 85, 16777217, 0, 0, 0, {0, 0, 0, 0}},
    {0, 0, 0, 0, 1, -1, 2779403690u, 426, 16777218, 0, 0, 0, {0, 0, 0, 0}},
    {0, 0, 0, 0, 1, -2, 305419896, 256, 16777219, 0, 0, 0, {0, 0, 0, 0}},
    {0, 0, 1, 0, 4, 0, 32, 0, 16777218, 0, 0, 0, {0, 0, 0, 0}},
    {0, 0, 0, 1, -1, 0, 0, 0, 16777216, 0, 0, 2, {0, 0, 0, 0}},
    {0, 0, 1, 1, -2, 0, 48, 0, 16777219, 0, 0, 2, {0, 0, 0, 0}},
    {0, 0, 3, 3, 5, 0, 0, 0, 16777216, 0, 0, 0, {0, 0, 0, 0}},
    {1, 0, 0, 0, -1, 0, 0, 0, 16777216, 0, 0, 0, {0, 0, 0, 0}},
    {1, 0, 0, 0, -1, 0, 0, 0, 16777216, 1, 0, 0, {0, 0, 0, 0}},
    {1, 0, 0, 0, -1, 0, 0, 0, 16777216, 0, 1, 0, {0, 0, 0, 0}},
    {4, 0, 0, 0, -1, 0, 0, 0, 16777216, 1, 2, 0, {3, 4, 0, 0}},
    {3, 0, 0, 0, -1, 0, 0, 0, 16777216, 3, 1, 0, {0, 0, 0, 0}},
    {0, 0, 0, 0, 1, 3, 108889, 326, 20972545, 0, 0, 0, {0, 0, 0, 0}},
};
// clang-format on
static_assert(std::size(records) == oa::test::row_count<decltype(sim_eval_unit_expr_cases)>);

struct Restore {
    KingdomsGame game{};
    KingdomsUnit actors[3]{};
    sim::core::units::UnitEnv pool{};
    sim::movement::Motion motion{};
    orders::OrderQueueEnv queue{};
    orders::KingdomsOrder nodes[5]{};
    uint8_t used[5]{};
    orders::OrderStore store{nodes, used, 5};
    std::array<sim::ai::squads::SquadTable, 1> tables{};
    sim::script::UnitScripts scripts_store{};
    app::UnitSession match{pool, queue, tables, scripts_store};
    const SimEvalUnitExprCase& row;
    const UnitCase& input;
    sb::Bank bank{};
    uint32_t definitions{}, placements{}, attachments{}, assignments{}, scripts{}, refreshes{};
    uint32_t activations{}, activated{};
    uint8_t goals[4 * orders::goal_slot_bytes]{};
    uint8_t taken[4]{};
    orders::GoalStore goal_store{goals, taken, 4};

    explicit Restore(size_t i) : row(sim_eval_unit_expr_cases[i]), input(records[i]) {
        OA_CHECK(sb::bank_reset(&bank));
        sb::bank_open_account(&bank, "Units");
        game.unit_array_begin = 71;
        game.unit_array_end = game.unit_array_begin + static_cast<uint32_t>(row.game_last.offset);
        game.players[0].squads = 1;
        actors[1].slot_index = 1;
        actors[1].flags = row.units_linked_flags;
        actors[2].slot_index = row.units_number;
        actors[2].squad_index = row.units_squad;
        actors[2].flags = row.units_flags;
        pool.game = &game;
        pool.units = actors;
        pool.unit_count = 3;
        pool.motion.blocks = &motion;
        pool.motion.capacity = 1;
        motion.speed = 17;
        pool.calls.context = this;
        pool.footprint.context = this;
        queue.game = &game;
        queue.units = actors;
        queue.unit_count = 3;
        queue.orders = &store;
        queue.goals = &goal_store;
        queue.hooks.context = this;
    }

    ~Restore() { sb::bank_destroy(&bank); }

    const SimEvalUnitExprCall* find(SimEvalUnitExprCalled which) const {
        for (uint32_t j = 0; j < row.call_count; ++j) {
            const auto& call = sim_eval_unit_expr_calls[row.first_call + j];
            if (call.called == which)
                return &call;
        }
        return nullptr;
    }

    static Restore& state(void* owner) { return *static_cast<Restore*>(owner); }

    static KingdomsUnit* create(
        sim::core::units::UnitEnv& env,
        uint32_t seat,
        uint32_t type,
        int32_t x,
        int32_t y,
        int32_t z,
        int32_t selector,
        uint32_t mode,
        uint32_t slot,
        int32_t count,
        int32_t add_pool
    ) {
        auto& test = state(env.calls.context);
        ++test.placements;
        const auto* call = test.find(sim_eval_unit_expr_calls_create);
        OA_CHECK(call);
        if (!call)
            return nullptr;
        const auto& args = call->arguments;
        OA_CHECK(seat == static_cast<uint8_t>(args[0].offset));
        OA_CHECK(type == args[1].offset);
        OA_CHECK(x == args[2].offset);
        OA_CHECK(y == args[3].offset);
        OA_CHECK(z == args[4].offset);
        OA_CHECK(selector == args[5].offset);
        OA_CHECK(mode == args[6].offset);
        OA_CHECK(slot == static_cast<uint16_t>(args[7].offset));
        OA_CHECK(count == args[8].offset);
        OA_CHECK(add_pool == args[9].offset);
        if (call->result.buffer < 0)
            return nullptr;
        auto& actor = test.actors[2];
        actor.flags = test.input.initial_flags;
        actor.motion = test.input.motion;
        if (std::strcmp(test.row.name, "partial_tracks") == 0) {
            actor.script_bits = 0xf0;
            actor.flag_tail = 0x15555000;
            std::memset(actor.track_unit, 0xff, sizeof actor.track_unit);
            actor.weapons[0].flags = 0xfff8;
        }
        return &actor;
    }

    void bind() {
        match.place = create;
        match.type = [](void* owner, const char* name) -> uint16_t {
            ++state(owner).definitions;
            OA_CHECK(std::strcmp(name, "EMEN") == 0);
            return 7;
        };
        pool.calls.send_carry_link = [](void* owner,
                                        KingdomsUnit& child,
                                        int32_t ref,
                                        int32_t piece,
                                        int32_t mode,
                                        int32_t play) {
            auto& test = state(owner);
            ++test.attachments;
            const auto* call = test.find(sim_eval_unit_expr_calls_attach);
            OA_CHECK(call && &child == &test.actors[2]);
            if (!call)
                return;
            OA_CHECK(ref == test.game.unit_array_begin + call->arguments[1].offset);
            OA_CHECK(static_cast<uint32_t>(piece) == call->arguments[2].offset);
            OA_CHECK(mode == call->arguments[3].offset);
            OA_CHECK(play == call->arguments[4].offset);
        };
        pool.calls.assign_squad = [](void* owner, KingdomsUnit& actor, int32_t index) {
            auto& test = state(owner);
            ++test.assignments;
            const auto* call = test.find(sim_eval_unit_expr_calls_assign);
            OA_CHECK(call && index == call->arguments[1].offset);
            OA_CHECK(&actor == &test.actors[2]);
        };
        match.script = [](app::UnitSession& session, KingdomsUnit& actor, sb::Bank& section) {
            auto& test = state(session.pool.calls.context);
            ++test.scripts;
            OA_CHECK(&actor == &test.actors[2]);
            OA_CHECK(&section == &test.bank);
            sb::bank_blob_seek(&section, 0);
            uint8_t tag{};
            OA_CHECK(sb::bank_blob_read(&section, &tag, 1) == 1);
            OA_CHECK(tag == 87);
            OA_CHECK(actor.node_list == test.input.ordinary);
            OA_CHECK(actor.flagged_node_list == test.input.secondary);
        };
        match.refresh = [](KingdomsUnit& actor,
                           const sim::map::MapWorld&,
                           const sim::map::FootprintHooks& hooks) {
            auto& test = state(hooks.context);
            ++test.refreshes;
            OA_CHECK(test.scripts == 1);
            OA_CHECK(&actor == &test.actors[2]);
        };
        queue.hooks.saved_unit = [](void* owner, uint32_t word, sb::Bank& section) {
            return app::sim_eval_unit_expr(
                state(owner).match, static_cast<uint16_t>(word), section
            );
        };
        queue.hooks.kind_for_name = [](void*, const char* name) {
            return static_cast<uint8_t>(name[0] - '0');
        };
        queue.hooks.script_name = [](void*, uint8_t) { return "Move"; };
        queue.hooks.navigator_of = [](void* owner, oa_ref32 ref) {
            OA_CHECK(ref == state(owner).actors[2].motion);
            return 9u;
        };
        queue.hooks.bind_goal = [](void* owner, oa_ref32 navigator, uint32_t token) {
            auto& test = state(owner);
            ++test.activations;
            OA_CHECK(navigator == 9);
            OA_CHECK(test.scripts == 0);
            OA_CHECK(test.actors[2].flagged_node_list == test.input.secondary);
            test.activated = test.goal_store.read<sim::map::FlyingGoal::Owner>(token).order;
        };
    }

    void prepare() {
        if (auto* count = find(sim_eval_unit_expr_calls_count))
            sb::bank_set_int(&bank, "Number of Units", static_cast<int32_t>(count->result.offset));
        const auto* read = find(sim_eval_unit_expr_calls_read);
        if (!read)
            return;
        data::persist::SavedUnit blob{};
        if (find(sim_eval_unit_expr_calls_definition)) {
            static_assert(sizeof blob == sizeof unit_data);
            std::memcpy(&blob, unit_data, sizeof blob);
            store_le32(blob.order_count, input.orders);
            store_le32(blob.has_motion, input.motion);
            store_le16(blob.carrier, input.carrier);
            store_le16(blob.credit_unit, input.credit);
            blob.attach_piece = input.piece;
            blob.track_count = input.tracks;
            store_le32(blob.flags, input.flags);
            store_le32(blob.extra_flags, input.extra);
        }
        sb::bank_open_blob_id(&bank, 0);
        const auto bytes = static_cast<uint32_t>(read->result.offset);
        OA_CHECK(sb::bank_blob_write(&bank, &blob, bytes) == bytes);
        sb::bank_open_blob_name(&bank, "Script0");
        const uint8_t tag = 87;
        OA_CHECK(sb::bank_blob_write(&bank, &tag, 1) == 1);
        const uint8_t kinds[]{
            row.orders_kind0, row.orders_kind1, row.orders_kind2, row.orders_kind3
        };
        const uint32_t marks[]{
            row.orders_flags0, row.orders_flags1, row.orders_flags2, row.orders_flags3
        };
        for (uint32_t j = 0; j < input.orders; ++j) {
            if (!kinds[j])
                continue;
            char name[32]{};
            std::snprintf(name, sizeof name, "u0002m%04x", j);
            sb::bank_open_blob_name(&bank, name);
            orders::SavedOrder image{};
            image.unit_slot = 2;
            image.kind = kinds[j];
            image.marks = marks[j];
            image.goal_code = 4;
            OA_CHECK(sb::bank_blob_write(&bank, &image, sizeof image) == 82);
            std::snprintf(name, sizeof name, "u0002m%04x_name", j);
            char label[]{static_cast<char>('0' + kinds[j]), 0};
            sb::bank_set_text(&bank, name, label);
        }
    }

    void check() {
        bind();
        prepare();
        auto expected = actors[2];
        auto* result = app::sim_eval_unit_expr(match, row.slot, bank);
        OA_CHECK(result == (row.result.buffer < 0 ? nullptr : &actors[row.result.offset / 312]));
        OA_CHECK(definitions == (find(sim_eval_unit_expr_calls_definition) != nullptr));
        OA_CHECK(placements == (find(sim_eval_unit_expr_calls_create) != nullptr));
        OA_CHECK(attachments == (find(sim_eval_unit_expr_calls_attach) != nullptr));
        OA_CHECK(assignments == (find(sim_eval_unit_expr_calls_assign) != nullptr));
        OA_CHECK(scripts == (find(sim_eval_unit_expr_calls_script) != nullptr));
        OA_CHECK(refreshes == (find(sim_eval_unit_expr_calls_refresh) != nullptr));
        OA_CHECK(motion.speed == (find(sim_eval_unit_expr_calls_motion) ? 0 : 17));
        OA_CHECK(tables[0][13].formation == (find(sim_eval_unit_expr_calls_watched) != nullptr));
        for (uint32_t j = 0; j < row.call_count; ++j) {
            const auto& call = sim_eval_unit_expr_calls[row.first_call + j];
            if (call.called == sim_eval_unit_expr_calls_squad)
                OA_CHECK(
                    tables[0][call.arguments[1].offset].values[call.arguments[2].offset] ==
                    call.arguments[3].offset
                );
        }
        auto* bytes = reinterpret_cast<uint8_t*>(&expected);
        for (uint32_t j = 0; j < row.change_count; ++j) {
            const auto& change = sim_eval_unit_expr_changes[row.first_change + j];
            if (change.buffer == sim_eval_unit_expr_units)
                bytes[change.offset - 624] = change.value;
        }
        expected.node_list = input.ordinary;
        expected.flagged_node_list = input.secondary;
        expected.credit_unit = input.credited;
        OA_CHECK(std::memcmp(&actors[2], &expected, sizeof expected) == 0);
        const auto* activation = find(sim_eval_unit_expr_calls_activate);
        OA_CHECK(activations == (activation != nullptr));
        if (activation)
            OA_CHECK(activated == activation->arguments[0].offset / 114 + 1);
        OA_CHECK(store.cursor == input.orders);
        const uint8_t kinds[]{
            row.orders_kind0, row.orders_kind1, row.orders_kind2, row.orders_kind3
        };
        for (uint32_t j = 0; j < input.orders; ++j) {
            OA_CHECK(used[j + 1] == (kinds[j] != 0));
            OA_CHECK(nodes[j + 1].kind == kinds[j]);
            OA_CHECK(nodes[j + 1].next == input.next[j]);
        }
    }
};
} // namespace

int main() {
    for (size_t i = 0; i < std::size(records); ++i)
        std::make_unique<Restore>(i)->check();
    return oa::test::check_exit_status();
}
