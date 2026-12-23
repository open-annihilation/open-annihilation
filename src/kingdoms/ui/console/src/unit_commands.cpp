// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/console/unit_commands.hpp"

#include "command_lookup.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/kingdoms/ui/console/message_ring.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_misc.hpp"

#include <algorithm>
#include <cstring>

namespace oa::kingdoms::ui::console {
namespace {

namespace misc = data::defs_misc;

constexpr const char* names[]{
    "UnitCommand",
    "TogglePause",
    "CreateSquad",
    "RetrieveSquad",
    "RetrieveSquadAdd",
    "SelfDestruct",
    "SelectUnits",
    "SelectUnitsAdd",
    "SelectAllUnits",
    "SelectAllUnitsSelectedType",
    "SelectUnitsOnScreen",
    "SelectUnitsOnScreenAdd",
    "SelectUnitsOnScreenSelectedType",
    "TrackUnit",
    "TrackUnitReverse",
    "MapBookmarkStore",
    "MapBookmarkRetrieve",
    "MoveToLastReport",
    "MoveToNextUnit",
    "ToggleDamageBars",
    "UnitInfo",
    "F2Menu",
    "DiplomacyMenu",
    "Briefing",
    "SaveGame",
    "LoadGame",
    "NetScorecard",
    "ClearChat",
    "IncreaseSpeed",
    "DecreaseSpeed",
    "FullScreenRadar",
    "Facing",
    "FacingQueue",
    "DebugToggleMovie",
    "DebugUnitProbe",
    "DebugBuilderProbe",
    "DebugToggleDebug",
    "DebugToggleInfo",
    "DebugCycleMode",
    "DebugDestroyUnit",
    "DebugResetSearchProfile",
    "CopyUnitToClipboard",
    "CutUnitToClipboard",
    "PasteUnitFromClipboard"
};
static_assert(std::size(names) == unit_command_count);
constexpr uint32_t game_command = 16;
constexpr uint32_t debug_command = 4;

/// Orders a binding and a requested code by their full signed values.
bool before(const UnitKey& binding, int32_t code) {
    return binding.code < code;
}

/// Reads the key section, leaving the mounted copy eligible if it was absent.
bool read_keys(
    const AssetStore& store, const char* path, LoosePolicy policy, misc::KeyCommands& commands
) {
    const auto data = store.read_if_present(path, policy);
    if (!data || data->bytes.empty())
        return false;
    const auto& bytes = data->bytes;
    const std::string_view text{reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    return misc::read_key_commands(text, &commands) && commands.section_present;
}

/// Keeps the first nonempty command for each key in the sorted range.
void insert(UnitKeys& keys, const misc::KeyBinding& binding) {
    auto end = keys.rows.begin() + keys.count;
    auto pos = std::lower_bound(keys.rows.begin(), end, binding.code, before);
    if (pos != end && pos->code == binding.code)
        return;
    if (end == keys.rows.end() || binding.command.size() >= sizeof(UnitKey::command))
        not_implemented("key commands full");
    std::move_backward(pos, end, end + 1);
    pos->code = binding.code;
    std::memcpy(pos->command, binding.command.c_str(), binding.command.size() + 1);
    ++keys.count;
}

} // namespace

std::string_view UnitKeys::find(int32_t code) const noexcept {
    const auto end = rows.begin() + count;
    const auto pos = std::lower_bound(rows.begin(), end, code, before);
    if (pos == end || pos->code != code)
        return {};
    return pos->command;
}

void console_apply_unit_command(CommandContext& state, const CommandLine& line) {
    if (line.tokens.count <= 1)
        return;
    auto& ui = *command_lookup::need(state.command_ui, "unit menu");
    const auto& desktop = *command_lookup::need(state.selection, "selection desktop");
    // Resolve the summary under the first lock. The button looks up its own
    // state under a second lock and never reads the summary's labels.
    (void)hud::ui_hud_query_desktop_page(ui, desktop);
    hud::ui_hud_sync_patrol_buttons(state.game, console_get_token(line, 1, ""), ui);
}

void console_select_units(CommandContext& state, const CommandLine& line) {
    console_select_unit_mask(&line, 0, 0, "", state.unit_filters);
}

void console_select_units_add(CommandContext& state, const CommandLine& line) {
    console_select_unit_mask(&line, 1, 0, "", state.unit_filters);
}

void console_select_units_on_screen(CommandContext& state, const CommandLine& line) {
    if (line.tokens.count < 2) {
        hud::select_visible_units(*command_lookup::need(state.desktop, "battle desktop"), false);
        return;
    }
    console_select_unit_mask(&line, 0, 1, "", state.unit_filters);
}

void console_select_units_on_screen_add(CommandContext& state, const CommandLine& line) {
    if (line.tokens.count < 2) {
        hud::select_visible_units(*command_lookup::need(state.desktop, "battle desktop"), true);
        return;
    }
    console_select_unit_mask(&line, 1, 1, "", state.unit_filters);
}

void console_select_all_units_selected_type(CommandContext& state, const CommandLine&) {
    hud::select_matching_types(*command_lookup::need(state.desktop, "battle desktop"), false);
}

void console_select_units_on_screen_selected_type(CommandContext& state, const CommandLine&) {
    hud::select_matching_types(*command_lookup::need(state.desktop, "battle desktop"), true);
}

void console_clear_chat(CommandContext& state, const CommandLine&) {
    clear_message_ring(state.game);
}

void console_toggle_damage_bars(CommandContext& state, const CommandLine&) {
    auto& visual = *command_lookup::need(state.visual, "visual settings");
    visual.damage_bars = visual.damage_bars == 0;
}

void console_select_all_units(CommandContext& state, const CommandLine&) {
    hud::select_all_units(*command_lookup::need(state.desktop, "battle desktop"));
}

void console_exec_key_binding(CommandContext& state, const UnitKeys& keys, int32_t code) {
    console_exec_key_commands(state, keys.find(code));
}

void console_exec_key_commands(CommandContext& state, std::string_view commands) {
    if (commands.empty())
        return;
    // A command may replace the bindings before the rest of the line runs.
    char bound_commands[sizeof(UnitKey::command)]{};
    if (commands.size() >= sizeof(bound_commands))
        not_implemented("key commands length");
    std::memcpy(bound_commands, commands.data(), commands.size());
    auto* command = bound_commands;
    for (;;) {
        auto* comma = std::strchr(command, ',');
        if (comma)
            *comma = '\0';
        (void)console_exec_typed_line(state, command, 0);
        if (!comma)
            return;
        command = comma + 1;
    }
}

uint8_t console_effective_cheats(
    const KingdomsGame& game,
    const KingdomsMatchSettings& rules,
    const sim::core::units::MissionHeader& mission
) noexcept {
    constexpr int32_t campaign = 1;
    if (!game.mission || oa::data::mission_bind::campaign_kind(&mission) == campaign)
        return 0;
    return rules.allow_cheating;
}

std::span<const char* const> unit_command_names() noexcept {
    return names;
}

void tdf_load_keys(UnitKeys& keys, const AssetStore& store) {
    keys.count = 0;
    misc::KeyCommands commands;
    constexpr auto loose = LoosePolicy::prefer_loose;
    const bool local = store.provider("Keys.tdf", loose).kind == ProviderKind::loose &&
                       read_keys(store, "Keys.tdf", loose, commands);
    if (!local && !read_keys(store, "GameData/Keys.tdf", LoosePolicy::skip_when_keyed, commands))
        return;
    for (const auto& binding : commands.bindings)
        if (binding.command_set)
            insert(keys, binding);
}

void register_unit_commands(
    CommandTable& table,
    UnitKeys& keys,
    const AssetStore& store,
    oa_ref32 first_name,
    oa_ref32 first_handler
) {
    std::array<CommandBinding, unit_command_count + 1> rows{};
    oa_ref32 handler = first_handler;
    uint32_t mask = game_command;
    for (oa_ref32 i = 0; i < unit_command_count; ++i) {
        const auto name = first_name + i;
        if (std::strcmp(command_lookup::name_of(table, name), names[i]) != 0)
            not_implemented("unit command catalogue");
        if (std::string_view(names[i]) == "DebugToggleMovie")
            mask = debug_command;
        if (std::string_view(names[i]) == "FacingQueue")
            --handler;
        rows[i] = {name, handler++, mask};
    }
    console_register_command_list(table, rows);
    tdf_load_keys(keys, store);
}

} // namespace oa::kingdoms::ui::console
