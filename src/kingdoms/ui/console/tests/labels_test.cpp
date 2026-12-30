// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Status labels, console recipients and the profile and frame-rate keys.

#include "oa/kingdoms/ui/console.hpp"
#include "oa/kingdoms/ui/console/startup.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include "oa/ui/label_table/table.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <span>
#include <cstring>
#include <string_view>
#include <vector>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::console;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/console/tests/cases/labels_test.txt"
};

enum DisplayKeyBuffer : int8_t { display_key_game };

struct DisplayKeyCase {
    int32_t key{};
    uint32_t game_marks{};
    oa::test::Ref current{};
    int32_t profile{};
    int32_t rate{};
    uint8_t visible{};
    uint8_t unlocked{};
    int32_t result{};
    bool profile_written{};
    int32_t profile_after{};
    bool rate_written{};
    int32_t rate_after{};
    bool visible_written{};
    uint8_t visible_after{};
    bool unlocked_written{};
    uint8_t unlocked_after{};
    /// Index into display_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& display_key_cases = reference_file.cases<DisplayKeyCase, 51>("display_key");
inline const auto& display_key_changes = reference_file.changes<6>("display_key");

enum LoadedConsoleBuffer : int8_t {
    loaded_console_dialog,
    loaded_console_edit,
    loaded_console_game,
    loaded_console_roles
};

struct LoadedConsoleCase {
    oa::test::Ref self{};
    uint8_t dialog_editing{};
    int32_t dialog_width{};
    uint8_t roles_role0{};
    uint8_t roles_role1{};
    uint8_t roles_role2{};
    uint8_t roles_role3{};
    uint8_t roles_role4{};
    uint8_t roles_role5{};
    uint8_t roles_role6{};
    uint8_t roles_role7{};
    uint8_t roles_role8{};
    uint8_t roles_role9{};
    oa::test::Ref current{};
    oa::test::Ref result{};
    /// Index into loaded_console_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Place in a list that these checks do not read.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline const auto& loaded_console_cases =
    reference_file.cases<LoadedConsoleCase, 1>("loaded_console");
inline const auto& loaded_console_changes = reference_file.changes<38>("loaded_console");

enum BeforeLabelBuffer : int8_t {
    before_label_left,
    before_label_right,
    before_label_a,
    before_label_b
};

struct BeforeLabelCase {
    oa::test::Ref first{};
    oa::test::Ref second{};
    oa::test::Ref left_text{};
    oa::test::Ref right_text{};
    uint8_t a_word[4]{};
    uint8_t b_word[4]{};
    uint8_t result{};
};

inline const auto& before_label_cases = reference_file.cases<BeforeLabelCase, 6>("before_label");

enum InsertLabelsBuffer : int8_t { insert_labels_table, insert_labels_source, insert_labels_names };

struct InsertLabelsCase {
    oa::test::Ref block{};
    uint32_t size{};
    uint8_t names_letters[36]{};
    oa::test::Ref begin{};
    oa::test::Ref end{};
    oa::test::Ref capacity{};
    /// Index into insert_labels_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& insert_labels_cases = reference_file.cases<InsertLabelsCase, 4>("insert_labels");
inline const auto& insert_labels_changes = reference_file.changes<155>("insert_labels");

struct OrdersBlockCase {
    /// Index into orders_block_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrdersBlockCalled : uint8_t { orders_block_calls_append };

inline const auto& orders_block_cases = reference_file.cases<OrdersBlockCase, 1>("orders_block");
inline const auto& orders_block_calls =
    reference_file.calls<OrdersBlockCalled, 2, 1>("orders_block");

struct GroundBlockCase {
    /// Index into ground_block_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GroundBlockCalled : uint8_t { ground_block_calls_append };

inline const auto& ground_block_cases = reference_file.cases<GroundBlockCase, 1>("ground_block");
inline const auto& ground_block_calls =
    reference_file.calls<GroundBlockCalled, 2, 1>("ground_block");

struct AirBlockCase {
    /// Index into air_block_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AirBlockCalled : uint8_t { air_block_calls_append };

inline const auto& air_block_cases = reference_file.cases<AirBlockCase, 1>("air_block");
inline const auto& air_block_calls = reference_file.calls<AirBlockCalled, 2, 1>("air_block");

struct RegisterBlockCase {
    /// Index into register_block_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RegisterBlockCalled : uint8_t { register_block_calls_append, register_block_calls_directives };

inline const auto& register_block_cases =
    reference_file.cases<RegisterBlockCase, 1>("register_block");
inline const auto& register_block_calls =
    reference_file.calls<RegisterBlockCalled, 2, 5>("register_block");

void check_display_keys() {
    auto game = std::make_unique<KingdomsGame>();
    auto expected = std::make_unique<KingdomsGame>();
    for (const auto& c : display_key_cases) {
        DisplayKeys keys{c.profile, c.rate, c.visible, c.unlocked};
        game->phase_timer.phase_marks = c.game_marks;
        expected->phase_timer.phase_marks = c.game_marks;
        for (const auto& change :
             std::span(display_key_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == display_key_game);
            reinterpret_cast<uint8_t*>(expected.get())[change.offset] = change.value;
        }
        OA_CHECK(console_handle_display_key(keys, game->phase_timer, c.key) == c.result);
        OA_CHECK(keys.profile == (c.profile_written ? c.profile_after : c.profile));
        OA_CHECK(keys.rate == (c.rate_written ? c.rate_after : c.rate));
        OA_CHECK(keys.frame_rate == (c.visible_written ? c.visible_after : c.visible));
        OA_CHECK(keys.unlocked == (c.unlocked_written ? c.unlocked_after : c.unlocked));
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof *game) == 0);
    }
}

void check_label_order() {
    for (const auto& c : before_label_cases) {
        StatusLabel first{}, second{};
        first.name = reinterpret_cast<const char*>(c.a_word);
        second.name = reinterpret_cast<const char*>(c.b_word);
        OA_CHECK(static_cast<uint8_t>(oa::ui::label_table::label_less(first, second)) == c.result);
    }
    for (const auto& c : insert_labels_cases) {
        StatusTable table{};
        std::array<StatusLabel, 18> source{};
        std::array<sim::orders::ScriptKind, 77> expected{};
        for (uint32_t i = 0; i < c.size; ++i) {
            source[i].name = reinterpret_cast<const char*>(c.names_letters + 2 * i);
            source[i].script.name = 0x38001a00u + 2 * i;
        }
        for (const auto& change :
             std::span(insert_labels_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == insert_labels_table);
            reinterpret_cast<uint8_t*>(expected.data())[change.offset] = change.value;
        }
        console_insert_status_labels(table, std::span(source).first(c.size));
        OA_CHECK(table.count == c.size);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            OA_CHECK(std::memcmp(&table.labels[i].script, &expected[i], sizeof expected[i]) == 0);
        }
    }
}

struct MatchFlagCase {
    uint32_t flag{};
    bool flag_written{};
    uint32_t flag_after{};
};

inline const auto& match_flag_cases = reference_file.cases<MatchFlagCase, 1>("match_flag");

struct DirectivesCase {
    /// Index into directives_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DirectivesCalled : uint8_t { directives_calls_bind };

inline const auto& directives_cases = reference_file.cases<DirectivesCase, 1>("directives");
inline const auto& directives_calls = reference_file.calls<DirectivesCalled, 3, 3>("directives");

/// The command table of a match that has registered nothing yet.
struct EmptyMatch {
    KingdomsGame game{};
    oa::kingdoms::netgame::records::RecordSession session{game};
    MatchCommands commands{session};
};

void check_directives() {
    for (const auto& c : match_flag_cases) {
        auto flag = c.flag;
        core_set_quality_match_flag(flag);
        OA_CHECK(flag == c.flag_after);
    }
    for (const auto& c : directives_cases) {
        EmptyMatch match;
        const auto& table = match.commands.state.table;
        core_add_debug_vars(match.commands);
        OA_CHECK(table.count == c.call_count);
        const char* names[]{"plan", "weight", "limit"};
        constexpr oa_ref32 before = unit_command_count + match_command_count;
        for (oa_ref32 i = 0; i < c.call_count; ++i) {
            const auto& call = directives_calls[c.first_call + i];
            OA_CHECK(call.called == directives_calls_bind && call.argument_count == 3);
            const auto rows = table.rows.first(table.count);
            const auto row = std::ranges::find_if(rows, [&](const CommandBinding& each) {
                const oa_ref32 name = each.name;
                return name == before + i + 1;
            });
            OA_CHECK(row != rows.end());
            if (row == rows.end())
                continue;
            OA_CHECK(std::string_view(table.names[before + i]) == names[i]);
            OA_CHECK(row->mask == call.arguments[2].offset);
            OA_CHECK(row->handler != 0 && table.handlers[row->handler - 1] != nullptr);
        }
    }
}

enum ActionTextBuffer : int8_t {
    action_text_actor,
    action_text_order,
    action_text_labels,
    action_text_words,
    action_text_table,
    action_text_entry
};

struct ActionTextCase {
    const char* name{};
    oa::test::Ref unit{};
    oa::test::Ref actor_first{};
    uint8_t order_kind{};
    oa::test::Ref labels_ready{};
    oa::test::Ref labels_start{};
    oa::test::Ref labels_build{};
    oa::test::Ref labels_last{};
    oa::test::Ref table_begin{};
    oa::test::Ref table_end{};
    oa::test::Ref entry_key{};
    oa::test::Ref entry_value{};
    oa::test::Ref rows{};
    oa::test::Ref catalog{};
    oa::test::Ref result{};
};

inline const auto& action_text_cases = reference_file.cases<ActionTextCase, 8>("action_text");

void check_action_text() {
    for (const auto& c : action_text_cases) {
        char words[] = "A\0B\0C\0D\0E";
        const auto word = [&](oa::test::Ref ref) -> char* {
            return ref.buffer == action_text_words ? words + ref.offset : nullptr;
        };
        StatusTable table{};
        table.count = 77;
        table.labels[0].status_key = word(c.labels_ready);
        table.labels[1].status_key = word(c.labels_start);
        table.labels[27].status_key = word(c.labels_build);
        table.labels[76].status_key = word(c.labels_last);
        data::languages::TranslationEntry entry{word(c.entry_key), word(c.entry_value)};
        data::languages::TranslationTable language{};
        if (c.catalog.buffer == action_text_table) {
            language.entries = &entry;
            language.count = 1;
        }
        KingdomsUnit unit{};
        unit.node_list = c.actor_first.buffer == action_text_order ? 1 : 0;
        sim::orders::KingdomsOrder slots[2]{};
        slots[1].kind = c.order_kind;
        sim::orders::OrderStore store{slots, nullptr, 2};
        sim::orders::OrderQueueEnv queue{};
        queue.orders = &store;
        const auto* actor = c.unit.buffer == action_text_actor ? &unit : nullptr;
        OA_CHECK(text_lookup_indexed_string(actor, queue, table, language) == word(c.result));
    }
}

/// An order kind's record is its registered label, found at the kind's index.
void check_kind_records() {
    StatusTable table{};
    table.register_orders();
    const auto& move = sim_named_record_at(table, table.find("Move_Ground"));
    OA_CHECK(std::strcmp(move.name, "Move_Ground") == 0);
    OA_CHECK(move.options == 18 && move.script.code == 14);
    const auto& reclaim = sim_named_record_at(table, table.find("ReclaimArea"));
    OA_CHECK(reclaim.options == 34 && reclaim.script.code == 11);
}

void check_registered_labels() {
    struct Expected {
        const char* name{};
        const char* key{};
        uint8_t overlay{};
        uint32_t options{};
        uint32_t handler{};
        uint8_t code{};
        uint32_t marks{};
        uint32_t token{};
    };

    constexpr Expected expected[] = {
        {"", "UNITMISSIONCODE_READY", 0, 0, 1, 15, 0x00000000, 1},
        {"Activate", "UNITMISSIONCODE_ACTIVATE", 0, 0, 56, 19, 0x00008060, 56},
        {"AirStrike", "UNITMISSIONCODE_AIRSTRIKE", 2, 8, 36, 2, 0x01000600, 36},
        {"AirToAir", "UNITMISSIONCODE_AIRATTACK", 2, 8, 37, 1, 0x01000200, 37},
        {"AirToGround", "UNITMISSIONCODE_AIRATTACK", 2, 8, 38, 1, 0x01000200, 38},
        {"AirToGroundHover", "UNITMISSIONCODE_AIRATTACK", 2, 8, 39, 1, 0x01000200, 39},
        {"Attack_Chase", "UNITMISSIONCODE_ATTACK", 2, 24, 11, 1, 0x01000280, 11},
        {"Attack_Kamikaze", "UNITMISSIONCODE_ATTACK", 2, 24, 13, 1, 0x01000600, 13},
        {"Attack_Melee", "UNITMISSIONCODE_ATTACK", 2, 24, 12, 1, 0x01000280, 12},
        {"Attack_NoMove", "UNITMISSIONCODE_ATTACK", 2, 8, 55, 1, 0x00000280, 55},
        {"AttackSpecial", "UNITMISSIONCODE_ATTACK", 2, 24, 14, 1, 0x01000680, 14},
        {"AttackUType", "UNITMISSIONCODE_ATTACK", 0, 0, 73, 19, 0x00000004, 73},
        {"BeCarried", "UNITMISSIONCODE_BEINGTRANSPORTED", 0, 0, 69, 19, 0x00000024, 69},
        {"BuildingBuild", "UNITMISSIONCODE_BUILD", 0, 0, 63, 19, 0x0008010c, 63},
        {"BuildWeapon", "UNITMISSIONCODE_BUILD", 0, 0, 64, 19, 0x00060140, 64},
        {"Cloak_Off", "UNITMISSIONCODE_DECLOAK", 0, 0, 59, 19, 0x00008060, 59},
        {"Cloak_On", "UNITMISSIONCODE_CLOAK", 0, 0, 58, 19, 0x00008060, 58},
        {"Deactivate", "UNITMISSIONCODE_DEACTIVATE", 0, 0, 57, 19, 0x00008060, 57},
        {"Facing", "UNITMISSIONCODE_FACING", 0, 0, 25, 0, 0x01000000, 25},
        {"FacingNoFormation", "UNITMISSIONCODE_FACING", 0, 0, 25, 0, 0x00000000, 26},
        {"Follow_Ground", "UNITMISSIONCODE_GUARD", 1, 18, 9, 5, 0x03000200, 9},
        {"GetBuilt", "UNITMISSIONCODE_BEINGBUILT", 0, 0, 68, 19, 0x00000224, 68},
        {"Ground_Pickup", "UNITMISSIONCODE_LOAD", 2, 8, 17, 12, 0x01000200, 17},
        {"Ground_Unload", "UNITMISSIONCODE_UNLOAD", 2, 8, 18, 13, 0x01000400, 18},
        {"Guard_NoMove", "UNITMISSIONCODE_READY", 0, 0, 74, 19, 0x00000020, 74},
        {"HelpBuild", "UNITMISSIONCODE_BUILD", 2, 24, 20, 6, 0x00080208, 20},
        {"MakeSelectable", "UNITMISSIONCODE_AVAILABLE", 0, 0, 70, 19, 0x00000004, 70},
        {"MobileBuild", "UNITMISSIONCODE_BUILD", 3, 19, 19, 0, 0x00080508, 19},
        {"Move_Ground", "UNITMISSIONCODE_MOVE", 1, 18, 7, 14, 0x03000400, 7},
        {"Move_Ground_Formation", "UNITMISSIONCODE_STANDBY", 1, 18, 5, 14, 0x11000400, 5},
        {"Move_Ground_FormationStandby", "UNITMISSIONCODE_STANDBY", 1, 18, 5, 14, 0x15000400, 6},
        {"Move_Seek_Pickup", "UNITMISSIONCODE_SEEKTRANSPORT", 1, 18, 8, 14, 0x01000200, 8},
        {"Paralyze", "UNITMISSIONCODE_PARALYZED", 0, 0, 67, 19, 0x00000024, 67},
        {"Park", "UNITMISSIONCODE_PARK", 0, 0, 15, 14, 0x00000200, 15},
        {"Patrol", "UNITMISSIONCODE_PATROL", 1, 18, 16, 7, 0x03000410, 16},
        {"QMove", "UNITMISSIONCODE_READYORDERS", 1, 2, 76, 14, 0x00000400, 76},
        {"QPatrol", "UNITMISSIONCODE_READYORDERS", 1, 2, 76, 7, 0x00000400, 77},
        {"Reclaim", "UNITMISSIONCODE_RECLAIM", 1, 18, 23, 11, 0x00000800, 23},
        {"ReclaimArea", "UNITMISSIONCODE_RECLAIMAREA", 4, 34, 24, 11, 0x00000000, 24},
        {"RepairUnit", "UNITMISSIONCODE_REPAIR", 1, 18, 21, 6, 0x00080200, 21},
        {"Resurrect", "UNITMISSIONCODE_RESURRECT", 1, 18, 22, 10, 0x00000800, 22},
        {"SelfDestruct", "UNITMISSIONCODE_SELFDESTRUCT", 0, 0, 65, 19, 0x00020040, 65},
        {"SelfDestructFG", "UNITMISSIONCODE_SELFDESTRUCT", 0, 0, 65, 19, 0x00000000, 66},
        {"SelfRepair", "UNITMISSIONCODE_REPAIR", 0, 0, 75, 19, 0x00000204, 75},
        {"Standby", "UNITMISSIONCODE_STANDBY", 0, 16, 2, 15, 0x05010000, 2},
        {"Standby_Mine", "UNITMISSIONCODE_STANDBY", 0, 16, 3, 15, 0x00010000, 3},
        {"Standby_Wander", "UNITMISSIONCODE_WANDER", 0, 16, 4, 15, 0x00010000, 4},
        {"Standing_FireOrder", "UNITMISSIONCODE_ACKNOWLEDGE", 0, 0, 61, 19, 0x00008060, 61},
        {"Standing_MoveOrder", "UNITMISSIONCODE_ACKNOWLEDGE", 0, 0, 60, 19, 0x00008060, 60},
        {"Standing_UnitOrder", "UNITMISSIONCODE_ACKNOWLEDGE", 0, 0, 62, 19, 0x00008060, 62},
        {"Stop", "UNITMISSIONCODE_STOP", 0, 0, 54, 19, 0x00000000, 54},
        {"Suppress", "UNITMISSIONCODE_SUPPRESS", 2, 24, 10, 1, 0x01000410, 10},
        {"VTOL_Evade", "UNITMISSIONCODE_EVADE", 0, 0, 46, 19, 0x01000200, 46},
        {"VTOL_Follow", "UNITMISSIONCODE_GUARD", 1, 2, 34, 5, 0x01000200, 34},
        {"VTOL_GetRepaired", "UNITMISSION_READY", 0, 0, 49, 19, 0x00000200, 49},
        {"VTOL_HelpBuild", "UNITMISSIONCODE_BUILD", 2, 8, 41, 6, 0x00080208, 41},
        {"VTOL_LandIfCan", "UNITMISSIONCODE_LAND", 0, 0, 50, 19, 0x05000400, 50},
        {"VTOL_Landing", "UNITMISSIONCODE_MOVE", 2, 8, 31, 14, 0x01000600, 31},
        {"VTOL_MobileBuild", "UNITMISSIONCODE_BUILD", 3, 3, 40, 0, 0x00080508, 40},
        {"VTOL_Move", "UNITMISSIONCODE_MOVE", 1, 2, 30, 14, 0x01000402, 30},
        {"VTOL_Move_Formation", "UNITMISSIONCODE_FORMATION", 1, 2, 28, 14, 0x01000402, 28},
        {"VTOL_Move_FormationStandby", "UNITMISSIONCODE_FORMATION", 1, 2, 28, 14, 0x05000402, 29},
        {"VTOL_Patrol", "UNITMISSIONCODE_PATROL", 1, 2, 35, 7, 0x01000412, 35},
        {"VTOL_Pickup", "UNITMISSIONCODE_LOAD", 2, 8, 32, 12, 0x01000200, 32},
        {"VTOL_Reclaim", "UNITMISSIONCODE_RECLAIM", 1, 2, 44, 11, 0x00000800, 44},
        {"VTOL_ReclaimArea", "UNITMISSIONCODE_RECLAIMAREA", 1, 34, 45, 11, 0x00000000, 45},
        {"VTOL_RepairUnit", "UNITMISSIONCODE_REPAIR", 1, 2, 42, 6, 0x00080200, 42},
        {"VTOL_Resurrect", "UNITMISSIONCODE_RESURRECT", 1, 2, 43, 10, 0x00000800, 43},
        {"VTOL_SeekAttack", "UNITMISSIONCODE_SEEKATTACK", 0, 0, 47, 19, 0x01000600, 47},
        {"VTOL_SeekGuard", "UNITMISSIONCODE_SEEKGUARD", 0, 0, 48, 19, 0x01000600, 48},
        {"VTOL_Standby", "UNITMISSIONCODE_STANDBY", 0, 0, 27, 15, 0x05010000, 27},
        {"VTOL_StepOut", "UNITMISSIONCODE_AVOIDAIRTRAFFIC", 0, 0, 51, 14, 0x01000000, 51},
        {"VTOL_StepOutNoFormation",
         "UNITMISSIONCODE_AVOIDAIRTRAFFIC",
         0,
         0,
         51,
         14,
         0x00000000,
         53},
        {"VTOL_StepOutStandby", "UNITMISSIONCODE_AVOIDAIRTRAFFIC", 0, 0, 51, 14, 0x05000000, 52},
        {"VTOL_Unload", "UNITMISSIONCODE_UNLOAD", 2, 8, 33, 13, 0x01000400, 33},
        {"Wait", "UNITMISSIONCODE_WAIT", 0, 0, 71, 19, 0x00000004, 71},
        {"WaitForAttack", "UNITMISSIONCODE_WAITATTACK", 0, 0, 72, 19, 0x00000204, 72},
    };
    const auto check_block = [](const auto& cases, const auto& calls, const auto& labels) {
        for (const auto& c : cases) {
            OA_CHECK(c.call_count == 1);
            const auto& append = calls[c.first_call];
            OA_CHECK(append.argument_count == 2);
            OA_CHECK(append.arguments[0].buffer == -3);
            OA_CHECK(append.arguments[1].offset == static_cast<int64_t>(labels.size()));
            StatusTable table{};
            console_insert_status_labels(table, labels);
            OA_CHECK(table.count == labels.size());
        }
    };
    check_block(ground_block_cases, ground_block_calls, ground_labels);
    check_block(air_block_cases, air_block_calls, air_labels);
    check_block(orders_block_cases, orders_block_calls, order_labels);
    const std::span<const StatusLabel> blocks[]{
        ready_labels, ground_labels, air_labels, order_labels
    };
    for (const auto& c : register_block_cases) {
        StatusTable table{};
        OA_CHECK(c.call_count == 5);
        for (std::size_t index = 0; index < std::size(blocks); ++index) {
            const auto& call = register_block_calls[c.first_call + index];
            OA_CHECK(call.called == register_block_calls_append);
            OA_CHECK(call.arguments[1].offset == static_cast<int64_t>(blocks[index].size()));
        }
        OA_CHECK(register_block_calls[c.first_call + 4].called == register_block_calls_directives);
        EmptyMatch match;
        core_register_status_labels(table, match.commands);
        OA_CHECK(match.commands.state.table.count == 3);
        OA_CHECK(table.count == 77);
        for (std::size_t i = 0; i < std::size(expected); ++i) {
            const auto& label = table.labels[i];
            const auto& e = expected[i];
            OA_CHECK(label.name && std::string_view(label.name) == e.name);
            OA_CHECK(label.status_key && std::string_view(label.status_key) == e.key);
            OA_CHECK(static_cast<uint8_t>(label.overlay) == e.overlay);
            OA_CHECK(label.options == e.options);
            OA_CHECK(label.script.handler == e.handler);
            OA_CHECK(label.script.code == e.code);
            OA_CHECK(label.script.marks == e.marks);
            OA_CHECK(label.script.name == e.token);
        }
    }
}

void check_label_counts() {
    using namespace oa::kingdoms::ui::console;
    OA_CHECK(ready_label_count == 1);
    OA_CHECK(ground_label_count == 25);
    OA_CHECK(air_label_count == 27);
    OA_CHECK(order_label_count == 24);
    OA_CHECK(ready_label_count + ground_label_count + air_label_count + order_label_count == 77);
}

// A new dialog has no edit line, and the line is a four-byte reference just past the
// editing byte, as the program lays it out on every host.
void check_dialog_starts_without_edit_line() {
    using oa::kingdoms::ui::console::ConsoleDialog;
    const ConsoleDialog dialog{};
    OA_CHECK(dialog.edit == 0);
    OA_CHECK(dialog.editing == 0);
    OA_CHECK(sizeof dialog.edit == 4);
    OA_CHECK(sizeof(ConsoleDialog) == 0xba);
}

/// The two lists name the seats a line typed in the console reaches.
void check_recipients() {
    for (const auto& c : loaded_console_cases) {
        auto game = std::make_unique<KingdomsGame>();
        ConsoleDialog dialog{};

        struct Seats {
            KingdomsNetPlayerSetup setup[10]{};
            std::vector<oa_ref32> asked{};
        } seats;

        const uint8_t roles[]{
            c.roles_role0,
            c.roles_role1,
            c.roles_role2,
            c.roles_role3,
            c.roles_role4,
            c.roles_role5,
            c.roles_role6,
            c.roles_role7,
            c.roles_role8,
            c.roles_role9
        };
        constexpr uint32_t occupied[]{1, 0, 1, 1, 1, 1, 1, 1, 1, 256};
        constexpr uint8_t statuses[]{2, 2, 2, 1, 4, 3, 2, 3, 3, 3};
        constexpr uint16_t limits[]{0, 0, 1, 1, 1, 0, 0, 256, 1, 1};
        constexpr uint32_t positions[]{0, 0, 0, 0, 0, 0, 65536, 1, 0, 0};
        constexpr uint8_t indices[]{0, 1, 2, 3, 4, 10, 6, 7, 8, 9};
        for (uint32_t i = 0; i < 10; ++i) {
            auto& seat = game->players[i];
            seat.occupied = occupied[i];
            seat.player_info = occupied[i] ? i + 1 : 0;
            seat.status = statuses[i];
            seat.index = indices[i];
            seat.units_built = positions[i];
            seat.unit_limit = limits[i];
            seats.setup[i].role = roles[i];
        }
        std::fill_n(dialog.command_recipients, 10, uint8_t{165});
        std::fill_n(dialog.chat_recipients, 10, uint8_t{165});
        dialog.window.width = c.dialog_width;
        dialog.editing = c.dialog_editing;
        dialog.edit = 0xa5a5a5a5;
        // Of the bytes the opened console changes, only the two lists are this routine's.
        ConsoleDialog opened = dialog;
        for (const auto& change :
             std::span(loaded_console_changes).subspan(c.first_change, c.change_count)) {
            if (change.buffer == loaded_console_dialog)
                reinterpret_cast<uint8_t*>(&opened)[change.offset] = change.value;
        }
        ConsoleDialog expected = dialog;
        std::ranges::copy(opened.command_recipients, expected.command_recipients);
        std::ranges::copy(opened.chat_recipients, expected.chat_recipients);
        ConsoleOpenHooks hooks{};
        hooks.context = &seats;
        hooks.setup = [](void* p, oa_ref32 info) -> const KingdomsNetPlayerSetup& {
            auto& table = *static_cast<Seats*>(p);
            table.asked.push_back(info);
            OA_CHECK(info >= 1 && info <= 10);
            return table.setup[(info - 1) % 10];
        };
        console_choose_recipients(dialog, *game, hooks);
        // Every occupied seat is asked for once, and the empty second one is not.
        OA_CHECK((seats.asked == std::vector<oa_ref32>{1, 3, 4, 5, 6, 7, 8, 9, 10}));
        OA_CHECK(std::memcmp(&dialog, &expected, sizeof expected) == 0);
    }
}

} // namespace

int main() {
    check_label_counts();
    check_recipients();
    check_display_keys();
    check_label_order();
    check_directives();
    check_registered_labels();
    check_action_text();
    check_kind_records();
    check_dialog_starts_without_edit_line();
    oa::test::expect_abort_with("not implemented: pending", [] { not_implemented("pending"); });
    oa::test::expect_abort_with("not implemented: command table full", [] {
        EmptyMatch match;
        match.commands.rows.fill({1, 1, 0});
        match.commands.state.table.count = match.commands.rows.size();
        core_add_debug_vars(match.commands);
    });
    oa::test::expect_abort_with("status label table full", [] {
        StatusTable table{};
        console_insert_status_labels(table, ready_labels);
        console_insert_status_labels(table, ground_labels);
        console_insert_status_labels(table, air_labels);
        console_insert_status_labels(table, order_labels);
        console_insert_status_labels(table, ready_labels);
    });
    oa::test::expect_abort_with("not implemented: order kind", [] {
        StatusTable table{};
        table.register_orders();
        (void)sim_named_record_at(table, static_cast<uint8_t>(table.count));
    });
    return oa::test::check_exit_status();
}
