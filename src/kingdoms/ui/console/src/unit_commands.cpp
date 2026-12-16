// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/console/unit_commands.hpp"

#include "command_lookup.hpp"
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
