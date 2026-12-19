// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// In-game console setup, unit status labels and display shortcuts.
#include "oa/kingdoms/ui/console.hpp"

#include "oa/ui/label_table/table.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <utility>

namespace oa::kingdoms::ui::console {
namespace {

constexpr int32_t cycle_display = 0x118;
constexpr int32_t line_limit = 256;
constexpr uint8_t playing = 2;
constexpr uint8_t watching = 3;

/// Advances one phrase, keeping its position across keyboard repeats.
bool completed(const char* phrase, int32_t& position, int32_t key) {
    if (key == phrase[position]) {
        ++position;
        if (phrase[position] == '\0') {
            position = 0;
            return true;
        }
    } else if (position > 0 && key != phrase[position - 1]) {
        position = 0;
    }
    return false;
}

} // namespace

const std::array<StatusLabel, ready_label_count> ready_labels{{
    {"", "UNITMISSIONCODE_READY", LabelOverlay::none, 0, {{}, 1, {}, 15, 0x00000000, 1}},
}};

const std::array<StatusLabel, ground_label_count> ground_labels{{
    {"Standby", "UNITMISSIONCODE_STANDBY", LabelOverlay::none, 16, {{}, 2, {}, 15, 0x05010000, 2}},
    {"Standby_Mine",
     "UNITMISSIONCODE_STANDBY",
     LabelOverlay::none,
     16,
     {{}, 3, {}, 15, 0x00010000, 3}},
    {"Standby_Wander",
     "UNITMISSIONCODE_WANDER",
     LabelOverlay::none,
     16,
     {{}, 4, {}, 15, 0x00010000, 4}},
    {"Move_Ground_Formation",
     "UNITMISSIONCODE_STANDBY",
     LabelOverlay::path,
     18,
     {{}, 5, {}, 14, 0x11000400, 5}},
    {"Move_Ground_FormationStandby",
     "UNITMISSIONCODE_STANDBY",
     LabelOverlay::path,
     18,
     {{}, 5, {}, 14, 0x15000400, 6}},
    {"Move_Ground", "UNITMISSIONCODE_MOVE", LabelOverlay::path, 18, {{}, 7, {}, 14, 0x03000400, 7}},
    {"Move_Seek_Pickup",
     "UNITMISSIONCODE_SEEKTRANSPORT",
     LabelOverlay::path,
     18,
     {{}, 8, {}, 14, 0x01000200, 8}},
    {"Follow_Ground",
     "UNITMISSIONCODE_GUARD",
     LabelOverlay::path,
     18,
     {{}, 9, {}, 5, 0x03000200, 9}},
    {"Suppress",
     "UNITMISSIONCODE_SUPPRESS",
     LabelOverlay::weapon,
     24,
     {{}, 10, {}, 1, 0x01000410, 10}},
    {"Attack_Chase",
     "UNITMISSIONCODE_ATTACK",
     LabelOverlay::weapon,
     24,
     {{}, 11, {}, 1, 0x01000280, 11}},
    {"Attack_Melee",
     "UNITMISSIONCODE_ATTACK",
     LabelOverlay::weapon,
     24,
     {{}, 12, {}, 1, 0x01000280, 12}},
    {"Attack_Kamikaze",
     "UNITMISSIONCODE_ATTACK",
     LabelOverlay::weapon,
     24,
     {{}, 13, {}, 1, 0x01000600, 13}},
    {"AttackSpecial",
     "UNITMISSIONCODE_ATTACK",
     LabelOverlay::weapon,
     24,
     {{}, 14, {}, 1, 0x01000680, 14}},
    {"Park", "UNITMISSIONCODE_PARK", LabelOverlay::none, 0, {{}, 15, {}, 14, 0x00000200, 15}},
    {"Patrol", "UNITMISSIONCODE_PATROL", LabelOverlay::path, 18, {{}, 16, {}, 7, 0x03000410, 16}},
    {"Ground_Pickup",
     "UNITMISSIONCODE_LOAD",
     LabelOverlay::weapon,
     8,
     {{}, 17, {}, 12, 0x01000200, 17}},
    {"Ground_Unload",
     "UNITMISSIONCODE_UNLOAD",
     LabelOverlay::weapon,
     8,
     {{}, 18, {}, 13, 0x01000400, 18}},
    {"MobileBuild",
     "UNITMISSIONCODE_BUILD",
     LabelOverlay::build,
     19,
     {{}, 19, {}, 0, 0x00080508, 19}},
    {"HelpBuild",
     "UNITMISSIONCODE_BUILD",
     LabelOverlay::weapon,
     24,
     {{}, 20, {}, 6, 0x00080208, 20}},
    {"RepairUnit",
     "UNITMISSIONCODE_REPAIR",
     LabelOverlay::path,
     18,
     {{}, 21, {}, 6, 0x00080200, 21}},
    {"Resurrect",
     "UNITMISSIONCODE_RESURRECT",
     LabelOverlay::path,
     18,
     {{}, 22, {}, 10, 0x00000800, 22}},
    {"Reclaim",
     "UNITMISSIONCODE_RECLAIM",
     LabelOverlay::path,
     18,
     {{}, 23, {}, 11, 0x00000800, 23}},
    {"ReclaimArea",
     "UNITMISSIONCODE_RECLAIMAREA",
     LabelOverlay::beam,
     34,
     {{}, 24, {}, 11, 0x00000000, 24}},
    {"Facing", "UNITMISSIONCODE_FACING", LabelOverlay::none, 0, {{}, 25, {}, 0, 0x01000000, 25}},
    {"FacingNoFormation",
     "UNITMISSIONCODE_FACING",
     LabelOverlay::none,
     0,
     {{}, 25, {}, 0, 0x00000000, 26}},
}};

const std::array<StatusLabel, air_label_count> air_labels{{
    {"VTOL_Standby",
     "UNITMISSIONCODE_STANDBY",
     LabelOverlay::none,
     0,
     {{}, 27, {}, 15, 0x05010000, 27}},
    {"VTOL_Move_Formation",
     "UNITMISSIONCODE_FORMATION",
     LabelOverlay::path,
     2,
     {{}, 28, {}, 14, 0x01000402, 28}},
    {"VTOL_Move_FormationStandby",
     "UNITMISSIONCODE_FORMATION",
     LabelOverlay::path,
     2,
     {{}, 28, {}, 14, 0x05000402, 29}},
    {"VTOL_Move", "UNITMISSIONCODE_MOVE", LabelOverlay::path, 2, {{}, 30, {}, 14, 0x01000402, 30}},
    {"VTOL_Landing",
     "UNITMISSIONCODE_MOVE",
     LabelOverlay::weapon,
     8,
     {{}, 31, {}, 14, 0x01000600, 31}},
    {"VTOL_Pickup",
     "UNITMISSIONCODE_LOAD",
     LabelOverlay::weapon,
     8,
     {{}, 32, {}, 12, 0x01000200, 32}},
    {"VTOL_Unload",
     "UNITMISSIONCODE_UNLOAD",
     LabelOverlay::weapon,
     8,
     {{}, 33, {}, 13, 0x01000400, 33}},
    {"VTOL_Follow",
     "UNITMISSIONCODE_GUARD",
     LabelOverlay::path,
     2,
     {{}, 34, {}, 5, 0x01000200, 34}},
    {"VTOL_Patrol",
     "UNITMISSIONCODE_PATROL",
     LabelOverlay::path,
     2,
     {{}, 35, {}, 7, 0x01000412, 35}},
    {"AirStrike",
     "UNITMISSIONCODE_AIRSTRIKE",
     LabelOverlay::weapon,
     8,
     {{}, 36, {}, 2, 0x01000600, 36}},
    {"AirToAir",
     "UNITMISSIONCODE_AIRATTACK",
     LabelOverlay::weapon,
     8,
     {{}, 37, {}, 1, 0x01000200, 37}},
    {"AirToGround",
     "UNITMISSIONCODE_AIRATTACK",
     LabelOverlay::weapon,
     8,
     {{}, 38, {}, 1, 0x01000200, 38}},
    {"AirToGroundHover",
     "UNITMISSIONCODE_AIRATTACK",
     LabelOverlay::weapon,
     8,
     {{}, 39, {}, 1, 0x01000200, 39}},
    {"VTOL_MobileBuild",
     "UNITMISSIONCODE_BUILD",
     LabelOverlay::build,
     3,
     {{}, 40, {}, 0, 0x00080508, 40}},
    {"VTOL_HelpBuild",
     "UNITMISSIONCODE_BUILD",
     LabelOverlay::weapon,
     8,
     {{}, 41, {}, 6, 0x00080208, 41}},
    {"VTOL_RepairUnit",
     "UNITMISSIONCODE_REPAIR",
     LabelOverlay::path,
     2,
     {{}, 42, {}, 6, 0x00080200, 42}},
    {"VTOL_Resurrect",
     "UNITMISSIONCODE_RESURRECT",
     LabelOverlay::path,
     2,
     {{}, 43, {}, 10, 0x00000800, 43}},
    {"VTOL_Reclaim",
     "UNITMISSIONCODE_RECLAIM",
     LabelOverlay::path,
     2,
     {{}, 44, {}, 11, 0x00000800, 44}},
    {"VTOL_ReclaimArea",
     "UNITMISSIONCODE_RECLAIMAREA",
     LabelOverlay::path,
     34,
     {{}, 45, {}, 11, 0x00000000, 45}},
    {"VTOL_Evade",
     "UNITMISSIONCODE_EVADE",
     LabelOverlay::none,
     0,
     {{}, 46, {}, 19, 0x01000200, 46}},
    {"VTOL_SeekAttack",
     "UNITMISSIONCODE_SEEKATTACK",
     LabelOverlay::none,
     0,
     {{}, 47, {}, 19, 0x01000600, 47}},
    {"VTOL_SeekGuard",
     "UNITMISSIONCODE_SEEKGUARD",
     LabelOverlay::none,
     0,
     {{}, 48, {}, 19, 0x01000600, 48}},
    {"VTOL_GetRepaired",
     "UNITMISSION_READY",
     LabelOverlay::none,
     0,
     {{}, 49, {}, 19, 0x00000200, 49}},
    {"VTOL_LandIfCan",
     "UNITMISSIONCODE_LAND",
     LabelOverlay::none,
     0,
     {{}, 50, {}, 19, 0x05000400, 50}},
    {"VTOL_StepOut",
     "UNITMISSIONCODE_AVOIDAIRTRAFFIC",
     LabelOverlay::none,
     0,
     {{}, 51, {}, 14, 0x01000000, 51}},
    {"VTOL_StepOutStandby",
     "UNITMISSIONCODE_AVOIDAIRTRAFFIC",
     LabelOverlay::none,
     0,
     {{}, 51, {}, 14, 0x05000000, 52}},
    {"VTOL_StepOutNoFormation",
     "UNITMISSIONCODE_AVOIDAIRTRAFFIC",
     LabelOverlay::none,
     0,
     {{}, 51, {}, 14, 0x00000000, 53}},
}};

const std::array<StatusLabel, order_label_count> order_labels{{
    {"Stop", "UNITMISSIONCODE_STOP", LabelOverlay::none, 0, {{}, 54, {}, 19, 0x00000000, 54}},
    {"Attack_NoMove",
     "UNITMISSIONCODE_ATTACK",
     LabelOverlay::weapon,
     8,
     {{}, 55, {}, 1, 0x00000280, 55}},
    {"Activate",
     "UNITMISSIONCODE_ACTIVATE",
     LabelOverlay::none,
     0,
     {{}, 56, {}, 19, 0x00008060, 56}},
    {"Deactivate",
     "UNITMISSIONCODE_DEACTIVATE",
     LabelOverlay::none,
     0,
     {{}, 57, {}, 19, 0x00008060, 57}},
    {"Cloak_On", "UNITMISSIONCODE_CLOAK", LabelOverlay::none, 0, {{}, 58, {}, 19, 0x00008060, 58}},
    {"Cloak_Off",
     "UNITMISSIONCODE_DECLOAK",
     LabelOverlay::none,
     0,
     {{}, 59, {}, 19, 0x00008060, 59}},
    {"Standing_MoveOrder",
     "UNITMISSIONCODE_ACKNOWLEDGE",
     LabelOverlay::none,
     0,
     {{}, 60, {}, 19, 0x00008060, 60}},
    {"Standing_FireOrder",
     "UNITMISSIONCODE_ACKNOWLEDGE",
     LabelOverlay::none,
     0,
     {{}, 61, {}, 19, 0x00008060, 61}},
    {"Standing_UnitOrder",
     "UNITMISSIONCODE_ACKNOWLEDGE",
     LabelOverlay::none,
     0,
     {{}, 62, {}, 19, 0x00008060, 62}},
    {"BuildingBuild",
     "UNITMISSIONCODE_BUILD",
     LabelOverlay::none,
     0,
     {{}, 63, {}, 19, 0x0008010c, 63}},
    {"BuildWeapon",
     "UNITMISSIONCODE_BUILD",
     LabelOverlay::none,
     0,
     {{}, 64, {}, 19, 0x00060140, 64}},
    {"SelfDestruct",
     "UNITMISSIONCODE_SELFDESTRUCT",
     LabelOverlay::none,
     0,
     {{}, 65, {}, 19, 0x00020040, 65}},
    {"SelfDestructFG",
     "UNITMISSIONCODE_SELFDESTRUCT",
     LabelOverlay::none,
     0,
     {{}, 65, {}, 19, 0x00000000, 66}},
    {"Paralyze",
     "UNITMISSIONCODE_PARALYZED",
     LabelOverlay::none,
     0,
     {{}, 67, {}, 19, 0x00000024, 67}},
    {"GetBuilt",
     "UNITMISSIONCODE_BEINGBUILT",
     LabelOverlay::none,
     0,
     {{}, 68, {}, 19, 0x00000224, 68}},
    {"BeCarried",
     "UNITMISSIONCODE_BEINGTRANSPORTED",
     LabelOverlay::none,
     0,
     {{}, 69, {}, 19, 0x00000024, 69}},
    {"MakeSelectable",
     "UNITMISSIONCODE_AVAILABLE",
     LabelOverlay::none,
     0,
     {{}, 70, {}, 19, 0x00000004, 70}},
    {"Wait", "UNITMISSIONCODE_WAIT", LabelOverlay::none, 0, {{}, 71, {}, 19, 0x00000004, 71}},
    {"WaitForAttack",
     "UNITMISSIONCODE_WAITATTACK",
     LabelOverlay::none,
     0,
     {{}, 72, {}, 19, 0x00000204, 72}},
    {"AttackUType",
     "UNITMISSIONCODE_ATTACK",
     LabelOverlay::none,
     0,
     {{}, 73, {}, 19, 0x00000004, 73}},
    {"Guard_NoMove",
     "UNITMISSIONCODE_READY",
     LabelOverlay::none,
     0,
     {{}, 74, {}, 19, 0x00000020, 74}},
    {"SelfRepair",
     "UNITMISSIONCODE_REPAIR",
     LabelOverlay::none,
     0,
     {{}, 75, {}, 19, 0x00000204, 75}},
    {"QMove",
     "UNITMISSIONCODE_READYORDERS",
     LabelOverlay::path,
     2,
     {{}, 76, {}, 14, 0x00000400, 76}},
    {"QPatrol",
     "UNITMISSIONCODE_READYORDERS",
     LabelOverlay::path,
     2,
     {{}, 76, {}, 7, 0x00000400, 77}},
}};

void console_insert_status_labels(StatusTable& table, std::span<const StatusLabel> block) {
    constexpr uint32_t capacity = std::tuple_size_v<decltype(table.labels)>;
    if (!std::in_range<uint32_t>(block.size()) || !oa::ui::label_table::labels_insert(
                                                      table.labels.data(),
                                                      &table.count,
                                                      capacity,
                                                      block.data(),
                                                      static_cast<uint32_t>(block.size())
                                                  )) {
        std::fputs("status label table full\n", stderr);
        std::abort();
    }
}

void core_set_quality_match_flag(uint32_t& match) {
    match = 1;
}

void core_add_debug_vars(oa::ui::services::CommandTable& commands, ProfileDirectives handlers) {
    if (!handlers.plan)
        not_implemented("plan");
    if (!handlers.weight)
        not_implemented("weight");
    if (!handlers.limit)
        not_implemented("limit");
    const oa::ui::services::CommandRegistration entries[]{
        {profile_names[0], handlers.plan, profile_class},
        {profile_names[1], handlers.weight, profile_class},
        {profile_names[2], handlers.limit, profile_class},
        {}
    };
    if (!oa::ui::services::command_table_register(&commands, entries)) {
        std::fputs("profile command table full\n", stderr);
        std::abort();
    }
}

void StatusTable::register_orders() {
    console_insert_status_labels(*this, ready_labels);
    console_insert_status_labels(*this, ground_labels);
    console_insert_status_labels(*this, air_labels);
    console_insert_status_labels(*this, order_labels);
}

uint8_t StatusTable::find(const char* name) const noexcept {
    return oa::ui::label_table::labels_find(labels.data(), count, name);
}

const sim::orders::ScriptKind* StatusTable::script_at(uint8_t index) const noexcept {
    const auto* row = oa::ui::label_table::labels_entry(labels.data(), count, index);
    return row ? &row->script : nullptr;
}

const StatusLabel& sim_named_record_at(const StatusTable& table, uint8_t kind) {
    const auto* row = oa::ui::label_table::labels_entry(table.labels.data(), table.count, kind);
    if (!row)
        not_implemented("order kind");
    return *row;
}

const char* text_lookup_indexed_string(
    const KingdomsUnit* unit,
    const sim::orders::OrderQueueEnv& queue,
    const StatusTable& table,
    const data::languages::TranslationTable& language
) noexcept {
    const auto* order = unit ? sim::orders::order_from_slot(queue, unit->node_list) : nullptr;
    constexpr uint8_t ready = 0;
    const auto* row = oa::ui::label_table::labels_entry(
        table.labels.data(), table.count, order ? order->kind : ready
    );
    if (!row)
        not_implemented("order status label");
    return data::languages::translate(&language, row->status_key);
}

void core_register_status_labels(
    StatusTable& table, oa::ui::services::CommandTable& commands, ProfileDirectives handlers
) {
    table.register_orders();
    core_add_debug_vars(commands, handlers);
}

void console_clear_status_labels(StatusTable& table) {
    oa::ui::label_table::labels_clear<StatusLabel>(&table.count);
}

int32_t console_handle_display_key(DisplayKeys& state, KingdomsPhaseTimer& timer, int32_t key) {
    if (key >= 'A' && key <= 'Z') {
        key += 'a' - 'A';
    }
    if (key == '+') {
        state.rate = 0;
        state.profile = 0;
    }
    if (completed("+showprofile", state.profile, key)) {
        timer.phase_marks = timer.phase_marks == 0;
        state.unlocked = 1;
    }
    if (completed("+showframerate", state.rate, key)) {
        state.frame_rate = state.frame_rate == 0;
        state.unlocked = 1;
    }
    if (!state.unlocked || key != cycle_display) {
        return 0;
    }
    if (timer.phase_marks != 0) {
        state.frame_rate = 0;
        timer.phase_marks = 0;
    } else if (!state.frame_rate) {
        state.frame_rate = 1;
    } else {
        state.frame_rate = 0;
        timer.phase_marks = 1;
    }
    return 1;
}

ConsoleDialog& console_construct_dialog(
    ConsoleDialog& dialog,
    KingdomsGame& game,
    frontend::screens::ScreenMenuState& menu,
    const frontend::screens::ScreenHooks& screens,
    const gui::DesktopRecords& desktop,
    const ConsoleOpenHooks& hooks
) {
    // Frontend services identify the window by its address. Build the help
    // dialog in the store block itself, then keep its complete prefix.
    using frontend::screens::HelpDialog;
    static_assert(sizeof(HelpDialog) == offsetof(ConsoleDialog, command_recipients));
    void* storage = &dialog;
    // The edit flag follows the whole base and stays clear while the screen loads.
    dialog.editing = 0;
    HelpDialog initial{};
    std::memcpy(static_cast<void*>(&initial), storage, sizeof initial);
    auto& base = *std::construct_at(static_cast<HelpDialog*>(storage), initial);
    frontend::screens::build_empty_dialog(base, 1, 1, 1, screens);
    base.help.window.calls = hooks.console_calls;
    frontend::screens::ui_commit_help_text(base, "Console.gui", game, menu, screens);
    ConsoleDialog result{};
    std::memcpy(static_cast<void*>(&result), storage, sizeof result);
    auto& console = *std::construct_at(static_cast<ConsoleDialog*>(storage), result);

    const gui::ToolkitAccess access(desktop.store, desktop.hooks, desktop.desktop);
    console.edit =
        access.reference(gui::window_named(desktop, console.window, "ConsoleString", "SingleEdit"));
    if (!console.edit)
        not_implemented("ConsoleString");
    if (!hooks.set_length_limit)
        not_implemented("set_length_limit");
    hooks.set_length_limit(
        hooks.context, *access.resolve<KingdomsSingleEdit>(console.edit), line_limit
    );
    access.resolve<KingdomsSingleEdit>(console.edit)->scrolls = 1;
    console_choose_recipients(console, game, hooks);
    return console;
}

void console_choose_recipients(
    ConsoleDialog& dialog, const KingdomsGame& game, const ConsoleOpenHooks& hooks
) {
    for (int i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        const auto& seat = game.players[i];
        bool recipient = false;
        if (seat.occupied) {
            if (!hooks.setup)
                not_implemented("setup");
            const auto& setup = hooks.setup(hooks.context, seat.player_info);
            recipient = setup.role == OA_KINGDOMS_NET_ROLE_NAMES &&
                        (seat.status == playing || seat.status == watching) &&
                        seat.index != OA_KINGDOMS_PLAYER_COUNT &&
                        (seat.unit_limit != 0 || seat.units_built == 0);
        }
        dialog.chat_recipients[i] = recipient;
        dialog.command_recipients[i] = recipient;
    }
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::ui::console
