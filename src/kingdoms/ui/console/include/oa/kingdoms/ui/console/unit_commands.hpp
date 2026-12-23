// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit commands and the key bindings active for a match.
#pragma once

#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/ui/console/registration.hpp"

#include <array>
#include <string_view>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::ui::console {

/// Handler slots follow the names in order, except that FacingQueue uses Facing's slot.
inline constexpr size_t unit_command_count = 44;
inline constexpr size_t unit_handler_count = 43;

/// The keys file can set 335 codes. Each command occupies at most 499 bytes plus a zero.
inline constexpr size_t unit_key_capacity = 335;

#pragma pack(push, 1)

/// One active key. Codes include modifiers and need more than one byte.
struct UnitKey {
    int32_t code{};
    char command[500]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(UnitKey, 504);
OA_ASSERT_OFFSET(UnitKey, code, 0);
OA_ASSERT_OFFSET(UnitKey, command, 4);

/// Only nonempty commands have entries, in ascending key order.
struct UnitKeys {
    std::array<UnitKey, unit_key_capacity> rows{};
    size_t count{};

    /// Looks up a full key code, returning empty text for an unbound key.
    [[nodiscard]] std::string_view find(int32_t code) const noexcept;
};

/// Clicks the menu command named by the first argument.
/// @param[in,out] state match and controls of the active desktop
/// @param line parsed unit command
void console_apply_unit_command(CommandContext& state, const CommandLine& line);

/// Selects local units matching the named type or category.
/// @param[in,out] state match and current selection
/// @param line command and filter words
void console_select_units(CommandContext& state, const CommandLine& line);

/// Adds matching local units to the selection.
/// @param[in,out] state match and current selection
/// @param line command and filter words
void console_select_units_add(CommandContext& state, const CommandLine& line);

/// Selects visible local units, optionally filtered by type or category.
/// @param[in,out] state match and current selection
/// @param line command and filter words
void console_select_units_on_screen(CommandContext& state, const CommandLine& line);

/// Adds visible local units matching the optional filter.
/// @param[in,out] state match and current selection
/// @param line command and filter words
void console_select_units_on_screen_add(CommandContext& state, const CommandLine& line);

/// Extends the selection to every local unit of a selected type.
/// @param[in,out] state match and current selection
/// @param line invoking command
void console_select_all_units_selected_type(CommandContext& state, const CommandLine& line);

/// Extends the selection to visible local units of a selected type.
/// @param[in,out] state match and current selection
/// @param line invoking command
void console_select_units_on_screen_selected_type(CommandContext& state, const CommandLine& line);

/// Clears the message history without changing the selected units.
/// @param[in,out] state match holding the message ring
/// @param line invoking command
void console_clear_chat(CommandContext& state, const CommandLine& line);

/// Shows or hides damage bars on the next frame.
/// @param[in,out] state active visual settings
/// @param line invoking command
void console_toggle_damage_bars(CommandContext& state, const CommandLine& line);

/// Selects every available unit of the local seat.
/// @param[in,out] state match and current selection
/// @param line command line, with no arguments required
void console_select_all_units(CommandContext& state, const CommandLine& line);

/// Executes comma-separated commands without storing them in history.
/// @param[in,out] state live command table and match
/// @param commands the text of a key, shorter than a key's command field
void console_exec_key_commands(CommandContext& state, std::string_view commands);

/// Executes the comma-separated commands bound to a key without storing them in history.
/// @param[in,out] state live command table and match
/// @param keys active key bindings
/// @param code full key code including modifiers
void console_exec_key_binding(CommandContext& state, const UnitKeys& keys, int32_t code);

/// Reads the match's cheat switch outside the campaign.
/// @param game current match
/// @param rules match settings
/// @param mission header named by game.mission when a mission is active
/// @return zero without a mission or during the campaign, otherwise the settings byte
[[nodiscard]] uint8_t console_effective_cheats(
    const KingdomsGame& game,
    const KingdomsMatchSettings& rules,
    const sim::core::units::MissionHeader& mission
) noexcept;

/// Lists the command names for the owner's catalogue in registration order.
/// @return names with match-independent lifetime
[[nodiscard]] std::span<const char* const> unit_command_names() noexcept;

/// Clears the active keys and reads CUSTOMKEYS. A loose file with the section
/// replaces all bindings, even when the section has no values.
/// @param[out] keys match key bindings
/// @param store root for loose files and mounted game data
void tdf_load_keys(UnitKeys& keys, const AssetStore& store);

/// Registers the unit command list before loading key bindings.
/// @param[in,out] table command table with space for each new name
/// @param[out] keys active match bindings
/// @param store root for loose files and mounted game data
/// @param first_name one-based start of unit_command_names in the name catalogue
/// @param first_handler one-based start of the unit handlers in the handler catalogue
void register_unit_commands(
    CommandTable& table,
    UnitKeys& keys,
    const AssetStore& store,
    oa_ref32 first_name = 1,
    oa_ref32 first_handler = 1
);

} // namespace oa::kingdoms::ui::console
