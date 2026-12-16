// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit commands and the key bindings active for a match.
#pragma once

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
